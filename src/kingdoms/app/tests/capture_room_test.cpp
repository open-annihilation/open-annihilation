// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The battle room against the recorded games. The room's own player settings
// and machine-group reply are the next unused recorded message, and a
// retransmission has a pinned count. Sending battle-room chat, a team change
// and a locked game are room gaps: the room cannot produce them. A battle-room
// chat line from the other player is a fault the room owes when it refuses it.
// The ready-flag check uses the player count KingdomsPlayerInfo stores in the
// low nibble.

#include "lan.hpp"

#include "oa/kingdoms/media/video/display.hpp"
#include "oa/kingdoms/netgame/lobby/battle_room.hpp"
#include "oa/kingdoms/netgame/lobby/roster.hpp"
#include "oa/kingdoms/netgame/lobby/seats.hpp"
#include "oa/kingdoms/netgame/records.hpp"
#include "oa/netgame/transport/presence.hpp"
#include "oa/test/check.hpp"
#include "oa/test/game_data.hpp"
#include "oa/kingdoms/session/recording/recording_walk.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <span>
#include <sstream>
#include <string_view>
#include <utility>
#include <vector>

namespace {
using namespace oa::kingdoms;
namespace lobby = netgame::lobby;
namespace records = netgame::records;
namespace dplay = oa::netgame::dplay;

constexpr uint8_t probe = 0x02;
constexpr uint8_t spawn = 0x06, build_done = 0x12;
constexpr uint8_t chat = 0x05, loaded = 0x14, team = 0x15, colour_request = 0x16;
constexpr uint8_t colour_reply = 0x17, speed = 0x18, roster = 0x1c, roster_ack = 0x1d;
constexpr uint8_t setup = 0x1e, group_request = 0x1f, group_reply = 0x20, alliance = 0x21;
constexpr uint8_t reserved_loading = 0x22, load_state = 0x26, unit_state = 0x2c;
constexpr uint8_t unit_names = 0x2d, file_record = 0x2e;
constexpr uint8_t mirrored = 3;
constexpr int32_t joining = 2;

static_assert(sizeof(KingdomsPlayerInfo) == 156);
static_assert(offsetof(KingdomsPlayerInfo, side) == 0x85);
static_assert(offsetof(KingdomsPlayerInfo, host) == 0x87);

struct Named {
    uint8_t type{};
    std::string_view name;
};

constexpr Named named_types[] = {
    {chat, "chat"},
    {loaded, "loaded"},
    {team, "team"},
    {colour_request, "colour-request"},
    {colour_reply, "colour-reply"},
    {speed, "speed"},
    {roster, "roster"},
    {roster_ack, "roster-ack"},
    {setup, "setup"},
    {group_request, "group-request"},
    {group_reply, "group-reply"},
    {alliance, "alliance"},
    {reserved_loading, "reserved-loading"},
    {load_state, "load-state"},
    {unit_names, "unit-names"},
    {file_record, "file"},
};

/// One record in capture order. Named comparisons keep their own lists.
struct Mark {
    bool from_host{};
    uint8_t type{};
    uint32_t size{};
    uint32_t tick{};
};

struct Filed {
    std::array<int, 256> count{};
    std::array<std::vector<std::vector<uint8_t>>, 256> host_sent;
    std::array<std::vector<std::vector<uint8_t>>, 256> guest_sent;
    std::vector<std::vector<uint8_t>> host_pings;
    std::vector<std::vector<uint8_t>> guest_pings;
    /// Named records in capture order, true when the host machine sent them.
    std::vector<std::pair<bool, std::vector<uint8_t>>> order;
    /// Every record, including the ones the named-room comparison skips.
    std::vector<Mark> marks;
};

struct Tape {
    const Filed* file{};
    std::array<std::size_t, 256> host_used{};
    std::array<std::size_t, 256> guest_used{};

    void expect(bool from_host, const std::vector<uint8_t>& message) {
        if (message.empty()) {
            std::printf("mismatch type empty\n");
            OA_CHECK(false);
            return;
        }
        const auto type = message[0];
        const auto& recorded = from_host ? file->host_sent[type] : file->guest_sent[type];
        auto& at = from_host ? host_used[type] : guest_used[type];
        if (at >= recorded.size() || recorded[at] != message) {
            std::printf("mismatch type %02x index %zu\n", type, at);
            OA_CHECK(false);
            return;
        }
        ++at;
    }
};

bool failed() {
    return oa::test::failed_checks() != 0;
}

uint16_t network_word(std::span<const uint8_t> bytes, std::size_t at) {
    return static_cast<uint16_t>((bytes[at] << 8) | bytes[at + 1]);
}

bool named_type(uint8_t type) {
    for (const auto& item : named_types)
        if (item.type == type)
            return true;
    return false;
}

/// Reads one Ethernet packet. Records keep the IPv4 source so the host can be
/// told apart from the guest without a fixed address.
template <class OnRecord>
void read_packet(std::span<const uint8_t> packet, OnRecord&& on_record) {
    constexpr std::size_t ethernet = 14;
    constexpr uint16_t ipv4 = 0x0800;
    constexpr uint16_t fragments = 0x3fff;
    constexpr uint8_t udp = 17;
    constexpr uint8_t tcp = 6;
    if (packet.size() < ethernet || network_word(packet, 12) != ipv4)
        return;
    const auto ip = packet.subspan(ethernet);
    if (ip.size() < 20)
        return;
    const std::size_t header = (ip[0] & 15u) * 4;
    const auto length = network_word(ip, 2);
    if ((ip[0] >> 4) != 4 || header < 20 || length < header || length > ip.size() ||
        (network_word(ip, 6) & fragments) != 0)
        return;
    const auto data = ip.subspan(header, length - header);
    if (ip[9] != udp && ip[9] != tcp)
        return;
    if (data.size() < (ip[9] == udp ? 8u : 20u))
        return;
    const auto destination = network_word(data, 2);
    const std::array<uint8_t, 4> source{ip[12], ip[13], ip[14], ip[15]};
    oa::kingdoms::session::recording::CaptureCounts counts;
    oa::kingdoms::session::recording::Frames frames;
    const auto layout = records::kingdoms_record_layout();
    auto deliver = [&](std::span<const uint8_t> payload,
                       oa::kingdoms::session::recording::CaptureFraming framing) {
        oa::kingdoms::session::recording::split_capture_payload(
            payload,
            &layout,
            counts,
            framing,
            [&](std::span<const uint8_t> record) {
                on_record(source, record);
                return true;
            },
            frames
        );
    };
    if (ip[9] == udp) {
        if (destination < dplay::datagram_port_first || destination > dplay::datagram_port_last)
            return;
        const auto size = network_word(data, 4);
        if (size < 8 || size > data.size())
            return;
        deliver(
            data.subspan(8, size - 8), oa::kingdoms::session::recording::CaptureFraming::datagram
        );
        return;
    }
    const std::size_t start = (data[12] >> 4) * 4u;
    if (start < 20 || start > data.size() || destination < dplay::stream_port_first ||
        destination > dplay::stream_port_last)
        return;
    deliver(data.subspan(start), oa::kingdoms::session::recording::CaptureFraming::stream);
}

bool read_capture(const std::filesystem::path& path, Filed& filed) {
    std::ifstream in(path, std::ios::binary);
    if (!in)
        return false;
    const std::vector<uint8_t> bytes{std::istreambuf_iterator<char>(in), {}};
    constexpr std::size_t file_header = 24;
    constexpr std::size_t packet_header = 16;
    if (bytes.size() < file_header ||
        oa::netgame::load_u32(bytes.data()) != oa::kingdoms::session::recording::kPcapMagic)
        return false;
    auto rest = std::span<const uint8_t>(bytes).subspan(file_header);
    std::vector<std::pair<std::array<uint8_t, 4>, std::vector<uint8_t>>> records;
    while (!rest.empty()) {
        if (rest.size() < packet_header)
            return false;
        const auto saved = oa::netgame::load_u32(rest.data() + 8);
        const auto original = oa::netgame::load_u32(rest.data() + 12);
        rest = rest.subspan(packet_header);
        if (saved > rest.size() || saved > original)
            return false;
        if (saved == original) {
            read_packet(
                rest.first(saved),
                [&](std::array<uint8_t, 4> source, std::span<const uint8_t> record) {
                    records.push_back({source, {record.begin(), record.end()}});
                }
            );
        }
        rest = rest.subspan(saved);
    }
    std::array<uint8_t, 4> host_ip{};
    bool found_host = false;
    for (const auto& [source, record] : records) {
        if (record.size() == sizeof(KingdomsPlayerInfo) + 1 && record[0] == setup &&
            record[1 + offsetof(KingdomsPlayerInfo, host)] != 0) {
            host_ip = source;
            found_host = true;
            break;
        }
    }
    if (!found_host)
        return false;
    constexpr uint8_t battle = 0x06;
    bool loading = false;
    for (const auto& [source, record] : records) {
        if (record.empty())
            continue;
        const bool from_host = source == host_ip;
        const auto type = record[0];
        ++filed.count[type];
        uint32_t tick = 0;
        if (type == unit_state && record.size() >= 7)
            tick = oa::netgame::load_u32(record.data() + 3);
        filed.marks.push_back(Mark{from_host, type, static_cast<uint32_t>(record.size()), tick});
        if (type == battle)
            loading = false;
        if (type == load_state)
            loading = true;
        if (type == probe && loading)
            (from_host ? filed.host_pings : filed.guest_pings).push_back(record);
        if (!named_type(type))
            continue;
        (from_host ? filed.host_sent[type] : filed.guest_sent[type]).push_back(record);
        filed.order.push_back({from_host, record});
    }
    return true;
}

void print_counts(std::string_view which, const Filed& filed) {
    for (const auto& item : named_types) {
        const auto type = item.type;
        std::printf(
            "battle-room capture %.*s %02x %.*s total %d host-sent %zu guest-sent %zu\n",
            static_cast<int>(which.size()),
            which.data(),
            type,
            static_cast<int>(item.name.size()),
            item.name.data(),
            filed.count[type],
            filed.host_sent[type].size(),
            filed.guest_sent[type].size()
        );
    }
    int changes = 0;
    uint8_t previous_host = 0;
    uint8_t previous_guest = 0;
    bool seen_host = false;
    bool seen_guest = false;
    auto note = [&](bool from_host, const std::vector<uint8_t>& record) {
        if (record.size() < 1 + offsetof(KingdomsPlayerInfo, side) + 1)
            return;
        const auto side = record[1 + offsetof(KingdomsPlayerInfo, side)];
        auto& previous = from_host ? previous_host : previous_guest;
        auto& seen = from_host ? seen_host : seen_guest;
        if (seen && side != previous)
            ++changes;
        previous = side;
        seen = true;
    };
    for (const auto& record : filed.host_sent[setup])
        note(true, record);
    for (const auto& record : filed.guest_sent[setup])
        note(false, record);
    std::printf(
        "battle-room capture %.*s side-changes %d\n",
        static_cast<int>(which.size()),
        which.data(),
        changes
    );
    OA_CHECK(changes == 0);
    std::fflush(stdout);
}

int mark_at(const Filed& filed, bool from_host, uint8_t type, bool last) {
    int found = -1;
    for (int i = 0; i < static_cast<int>(filed.marks.size()); ++i) {
        if (filed.marks[static_cast<std::size_t>(i)].from_host != from_host ||
            filed.marks[static_cast<std::size_t>(i)].type != type)
            continue;
        found = i;
        if (!last)
            return found;
    }
    return found;
}

/// The load barrier itself is driven by `play_host`, `play_guest` and `drive_side`.
/// This records the order those captures already show. Each seat's first load
/// state precedes its first loaded record, and the host's loaded record precedes
/// the joiner's last one. After a seat's last loaded record, the next records
/// from that seat are a ping, a spawn, a build completion, a load state or a
/// unit-name record, and both a spawn and a build completion occur. The first
/// unit update is tick 1 and carries no movement.
void check_start(const Filed& filed) {
    OA_CHECK(filed.host_sent[loaded].size() == 1);
    OA_CHECK(filed.guest_sent[loaded].size() > 1);
    OA_CHECK(!filed.host_sent[load_state].empty());
    OA_CHECK(!filed.guest_sent[load_state].empty());
    const auto host_loaded = mark_at(filed, true, loaded, false);
    const auto guest_loaded = mark_at(filed, false, loaded, true);
    OA_CHECK(host_loaded >= 0);
    OA_CHECK(guest_loaded >= 0);
    OA_CHECK(host_loaded < guest_loaded);
    for (const bool from_host : {true, false}) {
        const auto first_state = mark_at(filed, from_host, load_state, false);
        const auto first_loaded = mark_at(filed, from_host, loaded, false);
        const auto last_loaded = mark_at(filed, from_host, loaded, true);
        const auto first_unit = mark_at(filed, from_host, unit_state, false);
        OA_CHECK(first_state >= 0);
        OA_CHECK(first_loaded >= 0);
        OA_CHECK(first_state < first_loaded);
        OA_CHECK(last_loaded >= 0);
        OA_CHECK(first_unit > last_loaded);
        if (first_unit < 0)
            continue;
        const auto& unit = filed.marks[static_cast<std::size_t>(first_unit)];
        OA_CHECK(unit.size == 10);
        OA_CHECK(unit.tick == 1);
        bool saw_spawn = false;
        bool saw_build = false;
        for (int i = last_loaded + 1; i < first_unit; ++i) {
            const auto& mark = filed.marks[static_cast<std::size_t>(i)];
            if (mark.from_host != from_host)
                continue;
            const auto allowed = mark.type == probe || mark.type == spawn ||
                                 mark.type == build_done || mark.type == load_state ||
                                 mark.type == unit_names;
            if (!allowed)
                std::printf(
                    "opening type %02x between loaded and the first unit update\n", mark.type
                );
            OA_CHECK(allowed);
            saw_spawn = saw_spawn || mark.type == spawn;
            saw_build = saw_build || mark.type == build_done;
        }
        OA_CHECK(saw_spawn);
        OA_CHECK(saw_build);
    }
}

bool same_room(const Filed& host, const Filed& guest) {
    if (host.order.size() != guest.order.size())
        return false;
    for (std::size_t i = 0; i < host.order.size(); ++i)
        if (host.order[i] != guest.order[i])
            return false;
    return true;
}

struct Room {
    KingdomsGame game{};
    KingdomsNetSession network{};
    std::array<KingdomsPlayerInfo, OA_KINGDOMS_PLAYER_RECORD_COUNT> info{};
    sim::core::units::UnitEnv world{.game = &game};
    std::array<uint8_t, 512> packet{};
    records::RecordSession delivery{game};
    records::Session match{game, network, world, info, packet};
    lobby::ColourOwners owners{};
    std::vector<std::vector<uint8_t>> inbox;
    std::vector<std::vector<uint8_t>> sent;
    uint32_t feed_from{};
    uint32_t feed_to{};
    int requests{};

    Room() {
        owners.fill(lobby::colour_free_mark);
        game.local_seat = 0;
        game.match_phase = joining;
        game.send_enable = OA_KINGDOMS_SEND_ENABLE;
        install();
    }

    static KingdomsPlayerInfo* lookup(void* context, oa_ref32 reference) {
        auto& room = *static_cast<Room*>(context);
        return &room.info.at(reference - 1);
    }

    lobby::RosterHooks roster() {
        return {
            .context = this,
            .info_for = lookup,
            .set_status = lobby::set_status<lookup>,
            .mission_kind = [](void*, oa_ref32) { return 0u; },
        };
    }

    uint32_t keep(uint32_t to, std::span<const uint8_t> bytes) {
        // A record addressed to this machine is already local. It is not a wire message.
        const auto local = game.players[game.local_seat].directplay_id;
        if (local != 0 && to == local)
            return 1;
        sent.emplace_back(bytes.begin(), bytes.end());
        if (!bytes.empty() && bytes[0] == group_request)
            ++requests;
        return 1;
    }

    std::size_t take_incoming(std::span<uint8_t> dest, KingdomsNetSession& net) {
        if (inbox.empty())
            return 0;
        auto message = std::move(inbox.front());
        inbox.erase(inbox.begin());
        if (message.size() > dest.size())
            return 0;
        std::memcpy(dest.data(), message.data(), message.size());
        net.receive_from = feed_from;
        net.receive_to = feed_to;
        return message.size();
    }

    void install() {
        delivery.queued = true;
        delivery.hooks.context = this;
        delivery.hooks.directed =
            [](void* ctx, uint32_t, uint32_t to, std::span<const uint8_t> bytes) {
                return static_cast<Room*>(ctx)->keep(to, bytes);
            };
        delivery.hooks.enqueue = [](void* ctx, uint32_t, std::span<const uint8_t> bytes) {
            return static_cast<Room*>(ctx)->keep(0, bytes);
        };
        delivery.hooks.flush = [](void*, uint32_t) {};
        delivery.hooks.progress = [](void*) -> uint8_t { return 0; };
        delivery.hooks.ready = [](void*, oa_ref32) -> uint8_t { return 1; };
        match.hooks.context = this;
        match.hooks.direct =
            [](
                void* ctx, uint32_t, uint32_t to, std::span<const uint8_t> bytes, records::Delivery
            ) { return static_cast<Room*>(ctx)->keep(to, bytes); };
        match.hooks.broadcast =
            [](void* ctx, uint32_t, std::span<const uint8_t> bytes, records::Delivery) {
                return static_cast<Room*>(ctx)->keep(0, bytes);
            };
        match.hooks.receive =
            [](
                void* ctx, std::span<uint8_t> dest, KingdomsNetSession& net, records::SessionNotice&
            ) { return static_cast<Room*>(ctx)->take_incoming(dest, net); };
        match.hooks.tick = [](void*) -> uint32_t { return 0; };
        match.hooks.groups = [](void* ctx) {
            lobby::net_note_shared_machines(static_cast<Room*>(ctx)->game);
        };
        match.hooks.timeout = [](void*) {};
        match.hooks.free_group = [](void* ctx) {
            return lobby::net_free_machine_group(static_cast<Room*>(ctx)->game);
        };
        match.hooks.colour = [](void* ctx, KingdomsPlayer& seat, int32_t wanted) {
            auto& room = *static_cast<Room*>(ctx);
            lobby::net_resolve_player_colour(room.owners, room.match, room.delivery, seat, wanted);
        };
        match.hooks.drop = [](void*, uint32_t) {};
    }

    void occupy(uint8_t slot, int8_t controller, uint32_t id, std::span<const uint8_t> body) {
        OA_CHECK(body.size() == sizeof(KingdomsPlayerInfo));
        auto& seat = game.players[slot];
        seat.player_info = static_cast<oa_ref32>(slot + 1);
        lobby::net_init_named_seat(game, slot, controller, -1, nullptr, nullptr, roster());
        seat.directplay_id = id;
        seat.index = slot;
        if (body.size() == sizeof(KingdomsPlayerInfo))
            std::memcpy(&info[slot], body.data(), sizeof(KingdomsPlayerInfo));
        if (info[slot].colour < owners.size())
            owners[info[slot].colour] = slot;
        ++game.player_count;
    }

    void feed(std::span<const uint8_t> bytes) {
        sent.clear();
        inbox.push_back({bytes.begin(), bytes.end()});
        const auto applied = records::net_dispatch_records(match);
        OA_CHECK(applied == 1);
        OA_CHECK(match.malformed == 0);
    }
};

std::span<const uint8_t> setup_body(const std::vector<uint8_t>& record) {
    OA_CHECK(record.size() == sizeof(KingdomsPlayerInfo) + 1);
    if (record.size() != sizeof(KingdomsPlayerInfo) + 1)
        return {};
    return {record.data() + 1, sizeof(KingdomsPlayerInfo)};
}

uint32_t player_id(const Filed& filed, uint8_t assign) {
    for (const auto& record : filed.guest_sent[group_request]) {
        if (record.size() >= 6 && record[1] == assign)
            return oa::netgame::load_u32(record.data() + 2);
    }
    OA_CHECK(false);
    return 0;
}

void take_sent(Room& room, Tape& tape, bool from_host) {
    for (const auto& message : room.sent)
        tape.expect(from_host, message);
    room.sent.clear();
}

void launch_room(Room& room, Tape& tape, bool hosting) {
    room.sent.clear();
    records::net_broadcast_load_state(room.delivery);
    OA_CHECK(room.sent.size() == 1);
    take_sent(room, tape, hosting);
    auto& own = room.info[room.game.local_seat];
    own.session_flags = lobby::net_ready_session_flags(
        own.session_flags, static_cast<uint8_t>(room.game.player_count), hosting
    );
    if (hosting) {
        room.sent.clear();
        records::net_send_player_setup(room.match);
        OA_CHECK(room.sent.size() == 1);
        take_sent(room, tape, true);
    }
    own.session_flags = lobby::net_entering_session_flags(own.session_flags);
    room.sent.clear();
    records::net_send_player_setup(room.match);
    OA_CHECK(room.sent.size() == 1);
    take_sent(room, tape, hosting);
}

void check_load(const Room& room, uint8_t slot, std::span<const uint8_t> record) {
    OA_CHECK(record.size() == 3);
    if (record.size() != 3)
        return;
    const auto& player = room.game.players[slot];
    OA_CHECK(player.load_state == record[1]);
    OA_CHECK((player.load_flag & OA_KINGDOMS_LOAD_MARK) == (record[2] & OA_KINGDOMS_LOAD_MARK));
}

void accept_sent(Room& room, Tape& tape, bool from_host, std::size_t count) {
    OA_CHECK(room.sent.size() == count);
    if (room.sent.size() == count)
        take_sent(room, tape, from_host);
    else
        room.sent.clear();
}

/// Guest join records go into the host room. Replies are the host's next
/// recorded message of the same type.
void play_host(const Filed& filed) {
    const auto host_id = player_id(filed, 0);
    const auto guest_id = player_id(filed, 1);
    if (failed() || filed.host_sent[setup].empty() || filed.guest_sent[setup].empty())
        return;
    auto held = std::make_unique<Room>();
    auto& room = *held;
    Tape tape{&filed};
    room.feed_from = guest_id;
    room.feed_to = host_id;
    const auto local = static_cast<int8_t>(records::setup_seat_rules.status_local);
    room.occupy(0, local, host_id, setup_body(filed.host_sent[setup][0]));
    records::net_exchange_machine_group(room.match);
    OA_CHECK(room.sent.empty());
    room.occupy(1, mirrored, guest_id, setup_body(filed.guest_sent[setup][0]));
    // A request addressed to this machine is dropped. The capture has no host group request.
    room.sent.clear();
    records::net_send_player_setup(room.match);
    accept_sent(room, tape, true, 1);
    room.sent.clear();
    lobby::net_forward_player_colour(room.game.players[1], -1, room.match.hooks);
    accept_sent(room, tape, true, 1);
    for (const auto& [from_host, record] : filed.order) {
        if (from_host || record.empty())
            continue;
        const auto type = record[0];
        if (type != colour_request && type != setup && type != group_request)
            continue;
        room.feed(record);
        if (type == setup) {
            OA_CHECK(room.sent.empty());
            OA_CHECK(
                std::memcmp(&room.info[1], record.data() + 1, sizeof(KingdomsPlayerInfo)) == 0
            );
        } else
            take_sent(room, tape, true);
        if (failed())
            return;
    }
    room.sent.clear();
    lobby::net_store_player_count(room.info[0], static_cast<uint8_t>(room.game.player_count));
    records::net_send_player_setup(room.match);
    accept_sent(room, tape, true, 1);
    launch_room(room, tape, true);
    bool gate = false;
    for (const auto& [from_host, record] : filed.order) {
        if (from_host || record.empty())
            continue;
        const auto type = record[0];
        if (type == loaded) {
            if (!gate)
                room.game.loaded_gate = 0;
            room.feed(record);
            OA_CHECK(room.sent.empty());
            OA_CHECK(room.game.loaded_ack[1] == static_cast<uint8_t>(gate));
            room.game.loaded_gate = OA_KINGDOMS_LOADED_GATE_BIT;
            gate = true;
        } else if (type == roster_ack) {
            room.feed(record);
            OA_CHECK(room.sent.empty());
            const auto id = oa::netgame::load_u32(record.data() + 1);
            uint8_t slot = OA_KINGDOMS_PLAYER_COUNT;
            for (uint8_t i = 0; i < OA_KINGDOMS_PLAYER_COUNT; ++i)
                if (room.game.players[i].occupied && room.game.players[i].directplay_id == id)
                    slot = i;
            OA_CHECK(slot < OA_KINGDOMS_PLAYER_COUNT);
            if (slot < OA_KINGDOMS_PLAYER_COUNT)
                OA_CHECK(room.game.roster_ack[slot] == 1);
        } else if (type == load_state) {
            room.feed(record);
            OA_CHECK(room.sent.empty());
            check_load(room, 1, record);
        }
        if (failed())
            return;
    }
    OA_CHECK(room.requests == 0);
    OA_CHECK(tape.host_used[colour_reply] == filed.host_sent[colour_reply].size());
    OA_CHECK(tape.host_used[setup] == filed.host_sent[setup].size());
    OA_CHECK(tape.host_used[group_reply] == filed.host_sent[group_reply].size());
    OA_CHECK(tape.host_used[load_state] >= 1);
    std::printf(
        "battle-room host-room load-state emitted %zu of %zu\n",
        tape.host_used[load_state],
        filed.host_sent[load_state].size()
    );
}

/// Host setup, roster and ready records go into the guest room.
void play_guest(const Filed& filed) {
    const auto host_id = player_id(filed, 0);
    const auto guest_id = player_id(filed, 1);
    if (failed() || filed.host_sent[setup].empty() || filed.guest_sent[setup].empty())
        return;
    auto held = std::make_unique<Room>();
    auto& room = *held;
    Tape tape{&filed};
    std::vector<std::vector<uint8_t>> emitted_requests;
    room.feed_from = host_id;
    room.feed_to = guest_id;
    const auto local = static_cast<int8_t>(records::setup_seat_rules.status_local);
    room.occupy(0, local, guest_id, setup_body(filed.guest_sent[setup][0]));
    room.occupy(1, mirrored, host_id, setup_body(filed.host_sent[setup][0]));
    for (const auto colour : {0, 0, -1}) {
        room.sent.clear();
        lobby::net_forward_player_colour(room.game.players[0], colour, room.match.hooks);
        accept_sent(room, tape, false, 1);
    }
    room.sent.clear();
    records::net_send_player_setup(room.match);
    accept_sent(room, tape, false, 3);
    if (filed.host_sent[colour_reply].empty())
        return;
    room.feed(filed.host_sent[colour_reply][0]);
    accept_sent(room, tape, false, 3);
    if (lobby::net_take_host_map(room.info[0], room.info[1])) {
        room.sent.clear();
        records::net_send_player_setup(room.match);
        accept_sent(room, tape, false, 3);
    }
    for (const auto& record : filed.host_sent[group_reply]) {
        room.feed(record);
        OA_CHECK(room.sent.empty());
    }
    // The sends above already compared their requests. Retries must equal
    // one of those recorded payloads.
    for (std::size_t i = 0; i < tape.guest_used[group_request]; ++i)
        emitted_requests.push_back(filed.guest_sent[group_request][i]);
    room.sent.clear();
    lobby::net_toggle_seat_ready(room.info[0]);
    records::net_send_player_setup(room.match);
    accept_sent(room, tape, false, 1);
    launch_room(room, tape, false);
    for (std::size_t i = 1; i < filed.host_sent[colour_reply].size(); ++i) {
        room.feed(filed.host_sent[colour_reply][i]);
        OA_CHECK(room.sent.empty());
    }
    for (std::size_t i = 1; i < filed.host_sent[setup].size(); ++i) {
        const auto& record = filed.host_sent[setup][i];
        room.feed(record);
        OA_CHECK(room.sent.empty());
        OA_CHECK(std::memcmp(&room.info[1], record.data() + 1, sizeof(KingdomsPlayerInfo)) == 0);
    }
    for (const auto& record : filed.host_sent[roster]) {
        room.feed(record);
        accept_sent(room, tape, false, 1);
    }
    bool gate = false;
    for (const auto& record : filed.host_sent[loaded]) {
        if (!gate)
            room.game.loaded_gate = 0;
        room.feed(record);
        OA_CHECK(room.sent.empty());
        OA_CHECK(room.game.loaded_ack[1] == static_cast<uint8_t>(gate));
        room.game.loaded_gate = OA_KINGDOMS_LOADED_GATE_BIT;
        gate = true;
    }
    for (const auto& record : filed.host_sent[load_state]) {
        room.feed(record);
        OA_CHECK(room.sent.empty());
        check_load(room, 1, record);
    }
    const auto& requests = filed.guest_sent[group_request];
    for (std::size_t i = tape.guest_used[group_request]; i < requests.size(); ++i) {
        const auto known = std::find(emitted_requests.begin(), emitted_requests.end(), requests[i]);
        if (known == emitted_requests.end())
            std::printf("unmatched group-request index %zu\n", i);
        OA_CHECK(known != emitted_requests.end());
    }
    OA_CHECK(tape.guest_used[colour_request] == filed.guest_sent[colour_request].size());
    OA_CHECK(tape.guest_used[setup] == filed.guest_sent[setup].size());
    OA_CHECK(tape.guest_used[roster_ack] == filed.guest_sent[roster_ack].size());
    OA_CHECK(tape.guest_used[load_state] >= 1);
    std::printf(
        "battle-room guest-room group-request emitted %zu of %zu\n",
        tape.guest_used[group_request],
        requests.size()
    );
    std::printf(
        "battle-room guest-room load-state emitted %zu of %zu\n",
        tape.guest_used[load_state],
        filed.guest_sent[load_state].size()
    );
}

namespace app = oa::kingdoms::app;
namespace video = oa::kingdoms::media::video;

uint32_t send_loaded(void* owner) {
    auto& room = *static_cast<app::LanRoom*>(owner);
    uint32_t seed = 1;
    const records::RosterHooks hooks{
        .context = owner,
        .player_info = [](void* context, oa_ref32 ref) -> const KingdomsPlayerInfo& {
            return app::LoadProbe::info(
                *static_cast<app::LanRoom*>(context), static_cast<uint8_t>(ref - 1)
            );
        }
    };
    return records::net_send_loaded_and_roster(
        app::LoadProbe::delivery(room), app::LoadProbe::roster(room), seed, hooks
    );
}

struct ClockBox {
    double seconds{};
};

double clock_seconds(void* context) {
    return static_cast<ClockBox*>(context)->seconds;
}

std::vector<std::vector<uint8_t>>
of_type(const std::vector<std::vector<uint8_t>>& records, uint8_t type) {
    std::vector<std::vector<uint8_t>> found;
    for (const auto& record : records)
        if (!record.empty() && record[0] == type)
            found.push_back(record);
    return found;
}

void keep_batch(std::vector<std::vector<uint8_t>>& saved, std::vector<std::vector<uint8_t>> batch) {
    for (auto& record : batch)
        saved.push_back(std::move(record));
}

int poll_until_type(
    app::LanRoom& room, ClockBox& clock, uint8_t type, std::vector<std::vector<uint8_t>>& saved
) {
    for (int step = 0; step < 8; ++step) {
        clock.seconds += 1.0;
        if (!room.poll_load(&room, send_loaded))
            return 0;
        auto batch = app::LoadProbe::take_sent(room);
        const bool found = std::any_of(batch.begin(), batch.end(), [&](const auto& record) {
            return !record.empty() && record[0] == type;
        });
        keep_batch(saved, std::move(batch));
        if (found)
            return step + 1;
    }
    return 0;
}

void differ_setup(const uint8_t* built, const uint8_t* recorded) {
    struct Field {
        const char* name;
        std::size_t at;
        std::size_t size;
    };

    const Field fields[] = {
        {"map_name", offsetof(KingdomsPlayerInfo, map_name), 16},
        {"lobby_role", offsetof(KingdomsPlayerInfo, lobby_role), 1},
        {"side", offsetof(KingdomsPlayerInfo, side), 1},
        {"colour", offsetof(KingdomsPlayerInfo, colour), 1},
        {"host", offsetof(KingdomsPlayerInfo, host), 1},
        {"version", offsetof(KingdomsPlayerInfo, version), 2},
        {"stored_mark", offsetof(KingdomsPlayerInfo, stored_mark), 1},
        {"stored_text", offsetof(KingdomsPlayerInfo, stored_text), 8},
        {"unit_modulus_low", offsetof(KingdomsPlayerInfo, unit_modulus_low), 2},
        {"session_flags", offsetof(KingdomsPlayerInfo, session_flags), 1},
        {"flags", offsetof(KingdomsPlayerInfo, flags), 1},
        {"flags_hi", offsetof(KingdomsPlayerInfo, flags_hi), 1},
    };
    int differed = 0;
    for (const auto& field : fields) {
        if (std::memcmp(built + field.at, recorded + field.at, field.size) != 0) {
            std::printf("setup field differs %s\n", field.name);
            ++differed;
        }
    }
    auto named_at = [&](std::size_t index) {
        for (const auto& field : fields)
            if (index >= field.at && index < field.at + field.size)
                return true;
        return false;
    };
    for (std::size_t index = 0; index < sizeof(KingdomsPlayerInfo); ++index) {
        if (built[index] == recorded[index] || named_at(index))
            continue;
        std::printf("setup field differs offset %zu\n", index);
        ++differed;
    }
    if (differed == 0)
        std::printf("setup record matches\n");
    OA_CHECK(differed == 0);
}

void compare_records(
    const std::vector<std::vector<uint8_t>>& got,
    const std::vector<std::vector<uint8_t>>& recorded,
    const char* label
) {
    if (got.size() != recorded.size())
        std::printf("mismatch %s count %zu recorded %zu\n", label, got.size(), recorded.size());
    OA_CHECK(got.size() == recorded.size());
    const auto count = std::min(got.size(), recorded.size());
    for (std::size_t i = 0; i < count; ++i) {
        if (got[i] != recorded[i]) {
            std::printf("mismatch %s index %zu\n", label, i);
            OA_CHECK(false);
        }
    }
}

/// The room's own loading calls, with the display clock under the test's control.
void drive_side(const Filed& filed, bool hosting) {
    const auto local_id = player_id(filed, hosting ? 0 : 1);
    const auto remote_id = player_id(filed, hosting ? 1 : 0);
    if (failed() || !local_id || !remote_id)
        return;
    std::ostringstream out;
    app::LanRoom room(hosting, out);
    app::LoadProbe::arm(room, local_id, remote_id);
    if (!hosting)
        app::LoadProbe::info(room, 1).host = 1;
    const auto built = app::LoadProbe::take_sent(room);
    const auto& recorded_setups = hosting ? filed.host_sent[setup] : filed.guest_sent[setup];
    const std::vector<uint8_t>* first_built = nullptr;
    for (const auto& record : built) {
        if (!record.empty() && record[0] == setup) {
            first_built = &record;
            break;
        }
    }
    OA_CHECK(first_built != nullptr);
    OA_CHECK(!recorded_setups.empty());
    if (first_built && !recorded_setups.empty()) {
        if (first_built->size() != recorded_setups[0].size())
            std::printf("setup field differs length\n");
        OA_CHECK(first_built->size() == recorded_setups[0].size());
        if (first_built->size() == recorded_setups[0].size())
            differ_setup(first_built->data() + 1, recorded_setups[0].data() + 1);
    }
    const auto& peer_setup = hosting ? filed.guest_sent[setup] : filed.host_sent[setup];
    if (!peer_setup.empty()) {
        const auto& peer = peer_setup[0];
        if (peer.size() == 1 + sizeof(KingdomsPlayerInfo)) {
            const auto* info = peer.data() + 1;
            char map_name[17]{};
            std::memcpy(map_name, info + offsetof(KingdomsPlayerInfo, map_name), 16);
            std::printf(
                "load-barrier peer setup map %.16s role %u host %u colour %u version %u mark %u\n",
                map_name,
                info[offsetof(KingdomsPlayerInfo, lobby_role)],
                info[offsetof(KingdomsPlayerInfo, host)],
                info[offsetof(KingdomsPlayerInfo, colour)],
                oa::netgame::load_u16(info + offsetof(KingdomsPlayerInfo, version)),
                info[offsetof(KingdomsPlayerInfo, stored_mark)]
            );
        }
        const auto accepted = app::LoadProbe::accept_record(room, peer);
        std::printf("load-barrier accept recorded setup %d\n", accepted ? 1 : 0);
        OA_CHECK(accepted);
        auto corrupted = peer_setup[0];
        if (corrupted.size() > 1 + offsetof(KingdomsPlayerInfo, version))
            corrupted[1 + offsetof(KingdomsPlayerInfo, version)] ^= 0xff;
        OA_CHECK(!app::LoadProbe::accept_record(room, corrupted));
    }

    app::LoadProbe::prepare_mission(room);
    app::LoadProbe::mark_remote_loading(room);
    app::LoadProbe::reach(room, app::LanStage::starting);
    const auto started = room.start_loading();
    if (!started.empty())
        std::printf("load-barrier start %s\n", started.c_str());
    OA_CHECK(started.empty());
    app::LoadProbe::arm_name_finish(room);
    app::LoadProbe::reach(room, app::LanStage::agreed);

    ClockBox clock;
    video::DisplayTables display{};
    video::Countdowns timers{};
    // The room reads this rate back from the display. The test does not convert the gate.
    constexpr uint32_t match_rate = 30;
    video::video_set_time_scale(
        display, match_rate, timers, {.context = &clock, .seconds = clock_seconds}
    );
    OA_CHECK(display.time_scale == match_rate);
    room.bind_load_clock(display, {.context = &clock, .seconds = clock_seconds});

    const auto& recorded_loads =
        hosting ? filed.host_sent[load_state] : filed.guest_sent[load_state];
    std::vector<std::vector<uint8_t>> sent;
    if (recorded_loads.empty() || recorded_loads[0].size() < 3) {
        OA_CHECK(false);
        return;
    }
    // The display has already run, so the first pass is due while every
    // percentage is still zero. The test does not store a percentage first.
    clock.seconds = 2.0;
    OA_CHECK(room.poll_load(&room, send_loaded));
    auto opening = app::LoadProbe::take_sent(room);
    bool saw_opening = false;
    for (const auto& record : opening) {
        if (record.empty() || record[0] != load_state)
            continue;
        saw_opening = true;
        OA_CHECK(record == recorded_loads[0]);
    }
    OA_CHECK(saw_opening);
    keep_batch(sent, std::move(opening));
    for (std::size_t index = 1; index < recorded_loads.size(); ++index) {
        const auto& recorded = recorded_loads[index];
        if (recorded.size() < 2) {
            OA_CHECK(false);
            return;
        }
        app::LoadProbe::set_progress(room, recorded[1]);
        // One second of this display is its rate in scaled ticks. The gate is
        // 60 of those ticks, so the next record appears on the second step.
        const auto steps = poll_until_type(room, clock, load_state, sent);
        if (steps != 2) {
            std::printf("load-barrier no load-state for %02x steps %d\n", recorded[1], steps);
            OA_CHECK(false);
            return;
        }
    }
    compare_records(of_type(sent, load_state), recorded_loads, "load-state");

    const auto pings = of_type(sent, probe);
    const auto& recorded_pings = hosting ? filed.host_pings : filed.guest_pings;
    std::vector<std::vector<uint8_t>> zero_pings;
    for (const auto& record : recorded_pings) {
        if (record.size() == sizeof(records::wire::ClockMessage) &&
            std::memcmp(record.data() + 1, "\0\0\0\0", 4) == 0)
            zero_pings.push_back(record);
    }
    std::printf(
        "load-barrier ping time word is the local clock sample; sent %zu zero-id recorded %zu\n",
        pings.size(),
        zero_pings.size()
    );
    OA_CHECK(pings.size() == recorded_loads.size());
    OA_CHECK(zero_pings.size() == recorded_loads.size());
    const auto ping_count = std::min(pings.size(), zero_pings.size());
    for (std::size_t i = 0; i < ping_count; ++i) {
        OA_CHECK(pings[i].size() == sizeof(records::wire::ClockMessage));
        OA_CHECK(pings[i].size() == zero_pings[i].size());
        if (pings[i].size() == zero_pings[i].size() && pings[i].size() >= 5) {
            OA_CHECK(pings[i][0] == zero_pings[i][0]);
            OA_CHECK(std::memcmp(pings[i].data() + 1, zero_pings[i].data() + 1, 4) == 0);
        }
    }

    const auto names = of_type(sent, unit_names);
    const auto& recorded_names =
        hosting ? filed.host_sent[unit_names] : filed.guest_sent[unit_names];
    std::vector<std::vector<uint8_t>> short_names;
    int catalogue = 0;
    for (const auto& record : recorded_names) {
        if (record.size() == 3)
            short_names.push_back(record);
        else
            ++catalogue;
    }
    // The loading pass repeats the short finish. The catalogue bodies, and the
    // short finishes past the ones this drive sends, wait on the unit-name
    // exchange. The drive marks that exchange finished before these polls.
    OA_CHECK(catalogue == 13);
    OA_CHECK(short_names.size() == (hosting ? std::size_t{26} : std::size_t{31}));
    OA_CHECK(!names.empty());
    OA_CHECK(names.size() < short_names.size());
    for (const auto& record : names)
        OA_CHECK(record.size() == 3);
    for (std::size_t i = 0; i < names.size(); ++i)
        OA_CHECK(names[i] == short_names[i]);
    std::printf(
        "load-barrier unit-names sent %zu; %zu short finishes and %d catalogue bodies wait on "
        "the unit-name exchange\n",
        names.size(),
        short_names.size() - names.size(),
        catalogue
    );

    app::LoadProbe::game(room).loaded_gate = OA_KINGDOMS_LOADED_GATE_BIT;
    const auto mark = sent.size();
    if (hosting) {
        const auto roster_count = filed.host_sent[roster].size();
        for (std::size_t i = 0; i < roster_count; ++i) {
            OA_CHECK(room.poll_load(&room, send_loaded));
            keep_batch(sent, app::LoadProbe::take_sent(room));
        }
        app::LoadProbe::game(room).loaded_ack[1] = 1;
        app::LoadProbe::game(room).roster_ack[1] = 1;
        OA_CHECK(room.poll_load(&room, send_loaded));
        keep_batch(sent, app::LoadProbe::take_sent(room));
        const std::vector<std::vector<uint8_t>> phase(
            sent.begin() + static_cast<std::ptrdiff_t>(mark), sent.end()
        );
        compare_records(of_type(phase, roster), filed.host_sent[roster], "roster");
        compare_records(of_type(phase, loaded), filed.host_sent[loaded], "loaded");
    } else {
        for (std::size_t i = 0; i < filed.guest_sent[loaded].size(); ++i) {
            OA_CHECK(room.poll_load(&room, send_loaded));
            keep_batch(sent, app::LoadProbe::take_sent(room));
        }
        const std::vector<std::vector<uint8_t>> phase(
            sent.begin() + static_cast<std::ptrdiff_t>(mark), sent.end()
        );
        compare_records(of_type(phase, loaded), filed.guest_sent[loaded], "loaded");
        if (!filed.host_sent[roster].empty()) {
            app::LoadProbe::game(room).loaded_gate = 0;
            app::LoadProbe::feed(room, filed.host_sent[roster][0]);
            OA_CHECK(room.poll_load(&room, send_loaded));
            const auto acks = of_type(app::LoadProbe::take_sent(room), roster_ack);
            OA_CHECK(!acks.empty());
            if (!acks.empty() && !filed.guest_sent[roster_ack].empty())
                OA_CHECK(acks[0] == filed.guest_sent[roster_ack][0]);
        }
    }
    for (const auto& record : sent)
        OA_CHECK(record.empty() || (record[0] != reserved_loading && record[0] != file_record));
    std::printf("load-barrier %s sent no 22 or 2e\n", hosting ? "host" : "guest");
    std::printf(
        "load-barrier %s loaded-recorded %zu\n",
        hosting ? "host" : "guest",
        (hosting ? filed.host_sent[loaded] : filed.guest_sent[loaded]).size()
    );
}

void drive_load(const Filed& filed) {
    std::printf(
        "load-barrier admit not fed: the recording has no create-player image for that check\n"
    );
    drive_side(filed, true);
    if (failed())
        return;
    drive_side(filed, false);
    if (!failed())
        std::printf("load-barrier capture ran\n");
}

void check_tail() {
    std::ostringstream out;
    app::LanRoom room(true, out);
    app::LoadProbe::arm(room, 1, 2);
    OA_CHECK(room.host_id() != -1);
    OA_CHECK(room.load_screen_open());
    OA_CHECK(room.close_load_screen());
    OA_CHECK(!room.load_screen_open());
    OA_CHECK(!room.creator_left());
    constexpr uint8_t entering_bit = 0x80;
    OA_CHECK((app::LoadProbe::info(room, 0).session_flags & entering_bit) != 0);
    app::LoadProbe::note_link_failed(room);
    const auto flags = app::LoadProbe::info(room, 0).session_flags;
    OA_CHECK(!room.close_load_screen());
    OA_CHECK(room.creator_left());
    OA_CHECK(app::LoadProbe::info(room, 0).session_flags == flags);
    std::printf("load-barrier tail flag and creator\n");
}

/// Session flags store the player count in the low nibble. A stale low bit is
/// replaced, and the bit above that nibble stays. Only the host requests the
/// start. Neither result sets the entering bit.
void ready_flags_store_the_count() {
    constexpr uint8_t low_nibble = 0x0f;
    constexpr uint8_t kept_bit = 0x10;
    constexpr uint8_t start_bit = 0x40;
    constexpr uint8_t entering_bit = 0x80;
    constexpr uint8_t stale = static_cast<uint8_t>(kept_bit | 0x01);
    constexpr uint8_t players = 2;
    const auto guest = lobby::net_ready_session_flags(stale, players, false);
    const auto host = lobby::net_ready_session_flags(stale, players, true);
    OA_CHECK((guest & low_nibble) == players);
    OA_CHECK((host & low_nibble) == players);
    OA_CHECK((guest & kept_bit) == kept_bit);
    OA_CHECK((host & kept_bit) == kept_bit);
    OA_CHECK((guest & start_bit) == 0);
    OA_CHECK((host & start_bit) == start_bit);
    OA_CHECK((guest & entering_bit) == 0);
    OA_CHECK((host & entering_bit) == 0);
}

/// Equal map names do not copy the host's low option flag.
void equal_map_keeps_its_flags() {
    KingdomsPlayerInfo own{};
    KingdomsPlayerInfo host{};
    std::memcpy(own.map_name, "Isle", 5);
    std::memcpy(host.map_name, "Isle", 5);
    host.flags = OA_KINGDOMS_INFO_LOW_OPTION;
    OA_CHECK(!lobby::net_take_host_map(own, host));
    OA_CHECK(own.flags == 0);
    OA_CHECK(std::memcmp(own.map_name, "Isle", 5) == 0);
}

constexpr uint8_t hello_line[] = {chat, 'h', 'e', 'l', 'l', 'o', 0};
constexpr uint8_t password_tag_lo = 0x3b;
constexpr uint8_t password_tag_hi = 0x1c;
constexpr uint8_t password_flag = 0x0c;
constexpr std::size_t password_lo_at = 150;
constexpr std::size_t password_hi_at = 151;
constexpr std::size_t password_flag_at = 156;

struct LobbyExpect {
    const char* folder{};
    const char* label{};
    bool side{};
    bool team{};
    bool chat{};
    bool locked_capture{};
    int host_early{};
    int host_later{};
    int host_reorder{};
    int guest_early{};
    int guest_later{};
    int guest_reorder{};
    int host_unlocked_settings{};
    int guest_unlocked_settings{};
    int host_chat_tail{};
    int guest_chat_tail{};
};

struct LobbyPins {
    int early{};
    int later{};
    int reorder{};
    int unlocked_settings{};
    int chat_tail{};
    bool failed{};
};

bool seen_exact(
    const std::vector<std::vector<uint8_t>>& records,
    std::size_t end,
    const std::vector<uint8_t>& record
) {
    for (std::size_t index = 0; index < end; ++index)
        if (records[index] == record)
            return true;
    return false;
}

/// A locked capture differs from the unlocked settings the room sends, in the
/// tag after the stored text and in one high flag. The room cannot host a
/// locked game. Those three bytes are a room gap, not a password the room set.
/// A chat line the probe wrote differs in the bytes an earlier send left
/// behind. The room has no battle-room chat send.
bool matches_record(
    const std::vector<uint8_t>& got, const std::vector<uint8_t>& recorded, bool locked_capture
) {
    if (got == recorded)
        return true;
    if (got.empty() || recorded.empty() || got[0] != recorded[0] || got.size() != recorded.size())
        return false;
    if (locked_capture && got[0] == setup) {
        for (std::size_t index = 0; index < got.size(); ++index) {
            if (got[index] == recorded[index])
                continue;
            if (index != password_lo_at && index != password_hi_at && index != password_flag_at)
                return false;
        }
        return recorded.size() > password_flag_at && recorded[password_lo_at] == password_tag_lo &&
               recorded[password_hi_at] == password_tag_hi &&
               recorded[password_flag_at] == password_flag && got[password_lo_at] == 0 &&
               got[password_hi_at] == 0 && got[password_flag_at] == 0x08;
    }
    if (got[0] == chat && got.size() >= sizeof hello_line && recorded.size() >= sizeof hello_line) {
        return std::memcmp(got.data(), hello_line, sizeof hello_line) == 0 &&
               std::memcmp(recorded.data(), hello_line, sizeof hello_line) == 0;
    }
    return false;
}

bool seen_match(
    const std::vector<std::vector<uint8_t>>& records,
    std::size_t begin,
    const std::vector<uint8_t>& record,
    bool locked_capture
) {
    for (std::size_t index = begin; index < records.size(); ++index)
        if (matches_record(records[index], record, locked_capture) ||
            matches_record(record, records[index], locked_capture))
            return true;
    return false;
}

void count_special(
    const std::vector<uint8_t>& got, const std::vector<uint8_t>& recorded, LobbyPins& pins
) {
    if (got == recorded)
        return;
    if (!got.empty() && got[0] == setup) {
        int diffs = 0;
        for (std::size_t index = 0; index < got.size(); ++index)
            if (got[index] != recorded[index])
                ++diffs;
        pins.unlocked_settings += diffs;
        return;
    }
    if (!got.empty() && got[0] == chat) {
        for (std::size_t index = sizeof hello_line; index < got.size(); ++index)
            if (got[index] != recorded[index])
                ++pins.chat_tail;
    }
}

void align_records(
    const std::vector<std::vector<uint8_t>>& got,
    const std::vector<std::vector<uint8_t>>& recorded,
    bool locked_capture,
    const char* side,
    LobbyPins& pins
) {
    std::size_t got_at = 0;
    std::size_t recorded_at = 0;
    while (got_at < got.size() || recorded_at < recorded.size()) {
        if (got_at < got.size() && recorded_at < recorded.size() &&
            matches_record(got[got_at], recorded[recorded_at], locked_capture)) {
            count_special(got[got_at], recorded[recorded_at], pins);
            ++got_at;
            ++recorded_at;
            continue;
        }
        if (got_at < got.size() && seen_exact(got, got_at, got[got_at])) {
            ++pins.early;
            ++got_at;
            continue;
        }
        if (recorded_at < recorded.size() && seen_exact(got, got_at, recorded[recorded_at])) {
            ++pins.later;
            ++recorded_at;
            continue;
        }
        if (got_at < got.size() && recorded_at < recorded.size() &&
            seen_match(recorded, recorded_at + 1, got[got_at], locked_capture) &&
            seen_match(got, got_at + 1, recorded[recorded_at], locked_capture)) {
            ++pins.reorder;
            ++recorded_at;
            continue;
        }
        const auto& got_byte = got_at < got.size() && !got[got_at].empty() ? got[got_at][0] : 0;
        const auto& recorded_byte = recorded_at < recorded.size() && !recorded[recorded_at].empty()
                                        ? recorded[recorded_at][0]
                                        : 0;
        std::printf(
            "lobby mismatch %s got %02x index %zu/%zu recorded %02x index %zu/%zu\n",
            side,
            got_byte,
            got_at,
            got.size(),
            recorded_byte,
            recorded_at,
            recorded.size()
        );
        if (got_at < got.size() && recorded_at < recorded.size()) {
            const auto& left = got[got_at];
            const auto& right = recorded[recorded_at];
            const auto limit = std::min(left.size(), right.size());
            int shown = 0;
            for (std::size_t index = 0; index < limit && shown < 24; ++index) {
                if (left[index] == right[index])
                    continue;
                std::printf(
                    "lobby byte %s offset %zu got %02x recorded %02x\n",
                    side,
                    index,
                    left[index],
                    right[index]
                );
                ++shown;
            }
            if (left.size() != right.size())
                std::printf(
                    "lobby length %s got %zu recorded %zu\n", side, left.size(), right.size()
                );
        }
        auto sketch = [](const std::vector<std::vector<uint8_t>>& records) {
            std::string text;
            const auto count = std::min(records.size(), std::size_t{48});
            for (std::size_t index = 0; index < count; ++index) {
                char word[8];
                std::snprintf(
                    word, sizeof word, "%02x ", records[index].empty() ? 0 : records[index][0]
                );
                text += word;
            }
            if (records.size() > count)
                text += "...";
            return text;
        };
        std::printf("lobby got %s\n", sketch(got).c_str());
        std::printf("lobby recorded %s\n", sketch(recorded).c_str());
        pins.failed = true;
        OA_CHECK(false);
        return;
    }
}

void append_sent(
    std::vector<std::vector<uint8_t>>& saved, std::vector<std::vector<uint8_t>> batch
) {
    for (auto& record : batch)
        saved.push_back(std::move(record));
}

std::vector<std::vector<uint8_t>>
lobby_records(const std::vector<std::pair<bool, std::vector<uint8_t>>>& order, bool from_host) {
    std::vector<std::vector<uint8_t>> records;
    for (const auto& [host_sent, record] : order) {
        if (host_sent != from_host || record.empty())
            continue;
        const auto type = record[0];
        if (type == chat || type == colour_request || type == colour_reply || type == setup ||
            type == group_request || type == group_reply)
            records.push_back(record);
    }
    return records;
}

int captured_chat(const std::vector<std::pair<bool, std::vector<uint8_t>>>& order, bool from_host) {
    int count = 0;
    for (const auto& [host_sent, record] : order)
        if (host_sent == from_host && !record.empty() && record[0] == chat)
            ++count;
    return count;
}

/// Feeds the peer's lobby records, including each captured chat line. A refused
/// chat line is counted and the room is allowed to read the next record. The
/// refusal is a fault: the capture's clients accept the line and play on.
int feed_side(
    app::LanRoom& room,
    const std::vector<std::pair<bool, std::vector<uint8_t>>>& order,
    bool from_host,
    const uint8_t* types,
    std::size_t type_count,
    std::vector<std::vector<uint8_t>>& sent
) {
    int refused_chat = 0;
    for (const auto& [host_sent, record] : order) {
        if (host_sent != from_host || record.empty())
            continue;
        bool wanted = false;
        for (std::size_t index = 0; index < type_count; ++index)
            wanted = wanted || record[0] == types[index];
        if (!wanted)
            continue;
        const bool chat_line = record[0] == chat;
        const bool admitted = !chat_line || app::LoadProbe::accept_record(room, record);
        app::LoadProbe::feed(room, record);
        if (!app::LoadProbe::dispatch(room)) {
            if (chat_line && !admitted) {
                ++refused_chat;
                app::LoadProbe::continue_after_refusal(room);
                continue;
            }
            std::printf("lobby rejected %02x\n", record[0]);
            OA_CHECK(false);
            return refused_chat;
        }
        append_sent(sent, app::LoadProbe::take_sent(room));
    }
    return refused_chat;
}

void store_player_count(app::LanRoom& room) {
    auto& own = app::LoadProbe::info(room, 0);
    const uint8_t players = static_cast<uint8_t>(room.game().player_count);
    lobby::net_store_player_count(own, players);
    const uint8_t flags = own.session_flags;
    constexpr uint8_t count_nibble = 0x0f;
    OA_CHECK((flags & count_nibble) == players);
    app::LoadProbe::publish_setup(room);
}

void publish_ready(app::LanRoom& room, bool hosting) {
    auto& own = app::LoadProbe::info(room, 0);
    if (hosting) {
        const uint8_t players = static_cast<uint8_t>(room.game().player_count);
        const uint8_t flags = own.session_flags;
        own.session_flags = lobby::net_ready_session_flags(flags, players, true);
    } else
        lobby::net_toggle_seat_ready(own);
    app::LoadProbe::publish_setup(room);
}

void publish_entering(app::LanRoom& room, bool hosting) {
    auto& own = app::LoadProbe::info(room, 0);
    // Starting the mission stores the player count and then marks the machine
    // as entering. A guest sends only the entering settings; the host already
    // sent the counted ready settings.
    if (!hosting) {
        const uint8_t players = static_cast<uint8_t>(room.game().player_count);
        const uint8_t flags = own.session_flags;
        own.session_flags = lobby::net_ready_session_flags(flags, players, false);
    }
    const uint8_t flags = own.session_flags;
    own.session_flags = lobby::net_entering_session_flags(flags);
    app::LoadProbe::publish_setup(room);
}

void check_pins(
    const char* label,
    const char* side,
    const LobbyPins& pins,
    int early,
    int later,
    int reorder,
    int unlocked_settings,
    int chat_tail
) {
    std::printf(
        "lobby %s %s early %d later %d reorder %d unlocked-settings %d chat-tail %d\n",
        label,
        side,
        pins.early,
        pins.later,
        pins.reorder,
        pins.unlocked_settings,
        pins.chat_tail
    );
    if (pins.failed)
        return;
    if (pins.early != early || pins.later != later || pins.reorder != reorder ||
        pins.unlocked_settings != unlocked_settings || pins.chat_tail != chat_tail) {
        std::printf(
            "lobby pin %s %s expected early %d later %d reorder %d unlocked-settings %d chat-tail "
            "%d\n",
            label,
            side,
            early,
            later,
            reorder,
            unlocked_settings,
            chat_tail
        );
        OA_CHECK(false);
    }
}

/// Drives the eight-seat room with the two players in one recording.
void drive_lobby(const std::filesystem::path& dir, const LobbyExpect& expect) {
    const auto marks = oa::test::failed_checks();
    const auto stuck = [&] { return oa::test::failed_checks() != marks; };
    Filed filed;
    OA_CHECK(read_capture(dir / "host.pcap", filed));
    if (stuck())
        return;
    Filed join;
    OA_CHECK(read_capture(dir / "join.pcap", join));
    OA_CHECK(same_room(filed, join));
    OA_CHECK(filed.count[0x19] == 0);
    OA_CHECK(filed.count[alliance] == 0);
    const auto host_id = player_id(filed, 0);
    const auto guest_id = player_id(filed, 1);
    if (!host_id || !guest_id)
        return;

    const uint8_t guest_types[] = {colour_request, setup, group_request, chat};
    const uint8_t host_types[] = {colour_reply, setup, group_reply, chat};
    std::ostringstream host_out;
    app::LanRoom host_room(true, host_out);
    app::LoadProbe::arm(host_room, host_id, guest_id);
    const auto players = host_room.game().player_count;
    std::printf("eight-seat room players %d\n", static_cast<int>(players));
    OA_CHECK(players == 2);
    std::vector<std::vector<uint8_t>> host_sent;
    append_sent(host_sent, app::LoadProbe::take_sent(host_room));
    const int host_refused = feed_side(host_room, filed.order, false, guest_types, 4, host_sent);
    if (stuck())
        return;
    store_player_count(host_room);
    append_sent(host_sent, app::LoadProbe::take_sent(host_room));
    if (expect.side) {
        app::LoadProbe::reach(host_room, app::LanStage::seated);
        OA_CHECK(host_room.choose_side(1).empty());
        append_sent(host_sent, app::LoadProbe::take_sent(host_room));
    }
    if (expect.team) {
        // Room gap: the room has no team control. The test writes the byte so
        // the settings the room does send stay aligned with the capture.
        std::printf(
            "room gap: team change (the room has no control; the test wrote the team byte)\n"
        );
        auto& own = app::LoadProbe::info(host_room, 0);
        const uint8_t team_byte = 0;
        std::memcpy(own.block_after_copied_word, &team_byte, 1);
        app::LoadProbe::publish_setup(host_room);
        append_sent(host_sent, app::LoadProbe::take_sent(host_room));
    }
    if (expect.chat) {
        int hello = 0;
        for (const auto& [from_host, record] : filed.order) {
            (void)from_host;
            if (record.size() >= sizeof hello_line &&
                std::memcmp(record.data(), hello_line, sizeof hello_line) == 0)
                ++hello;
        }
        std::printf(
            "room gap: sending battle-room chat (the room has no send; the probe wrote the line; "
            "the capture holds %d hello lines)\n",
            hello
        );
        app::LoadProbe::say(host_room, "hello");
        append_sent(host_sent, app::LoadProbe::take_sent(host_room));
    }
    publish_ready(host_room, true);
    append_sent(host_sent, app::LoadProbe::take_sent(host_room));
    publish_entering(host_room, true);
    append_sent(host_sent, app::LoadProbe::take_sent(host_room));

    std::ostringstream guest_out;
    app::LanRoom guest_room(false, guest_out);
    app::LoadProbe::arm(guest_room, guest_id, host_id);
    OA_CHECK(guest_room.game().player_count == 2);
    std::vector<std::vector<uint8_t>> guest_sent;
    append_sent(guest_sent, app::LoadProbe::take_sent(guest_room));
    const int guest_refused = feed_side(guest_room, filed.order, true, host_types, 4, guest_sent);
    if (stuck())
        return;
    // The room copies the host's map once the host's settings have arrived.
    auto& guest_info = app::LoadProbe::info(guest_room, 0);
    const auto& host_info = app::LoadProbe::info(guest_room, 1);
    if (lobby::net_take_host_map(guest_info, host_info)) {
        app::LoadProbe::publish_setup(guest_room);
        append_sent(guest_sent, app::LoadProbe::take_sent(guest_room));
    }
    if (expect.chat) {
        app::LoadProbe::say(guest_room, "hello");
        append_sent(guest_sent, app::LoadProbe::take_sent(guest_room));
    }
    if (expect.locked_capture) {
        std::printf(
            "room gap: password (the room cannot host a locked game; it sent an unlocked game's "
            "settings 00 00 08 where the capture has 3b 1c 0c)\n"
        );
    }
    // The count is the fault. Each captured client accepts the other's line.
    const int guest_lines = captured_chat(filed.order, false);
    const int host_lines = captured_chat(filed.order, true);
    std::printf(
        "room refuses battle-room chat from an original peer host %d guest %d\n",
        host_refused,
        guest_refused
    );
    OA_CHECK(host_refused == guest_lines);
    OA_CHECK(guest_refused == host_lines);
    app::LoadProbe::reach(guest_room, app::LanStage::seated);
    publish_ready(guest_room, false);
    append_sent(guest_sent, app::LoadProbe::take_sent(guest_room));
    publish_entering(guest_room, false);
    append_sent(guest_sent, app::LoadProbe::take_sent(guest_room));

    for (const auto& record : host_sent)
        OA_CHECK(record.empty() || record[0] != oa::netgame::presence_record_type);
    for (const auto& record : guest_sent)
        OA_CHECK(record.empty() || record[0] != oa::netgame::presence_record_type);

    LobbyPins host_pins;
    LobbyPins guest_pins;
    align_records(
        host_sent, lobby_records(filed.order, true), expect.locked_capture, "host", host_pins
    );
    align_records(
        guest_sent, lobby_records(filed.order, false), expect.locked_capture, "guest", guest_pins
    );
    check_pins(
        expect.label,
        "host",
        host_pins,
        expect.host_early,
        expect.host_later,
        expect.host_reorder,
        expect.host_unlocked_settings,
        expect.host_chat_tail
    );
    check_pins(
        expect.label,
        "guest",
        guest_pins,
        expect.guest_early,
        expect.guest_later,
        expect.guest_reorder,
        expect.guest_unlocked_settings,
        expect.guest_chat_tail
    );
    std::fflush(stdout);
}

/// The engine record is sent only after the other machine has announced itself.
/// No recording contains one, so its bytes are not checked against a capture.
void check_engine_agreement() {
    std::ostringstream plain_out;
    app::LanRoom plain(true, plain_out);
    app::LoadProbe::arm(plain, 1, 2);
    const auto plain_sent = app::LoadProbe::take_sent(plain);
    int plain_agreement = 0;
    for (const auto& record : plain_sent)
        if (!record.empty() && record[0] == oa::netgame::presence_record_type)
            ++plain_agreement;
    OA_CHECK(plain_agreement == 0);

    std::ostringstream engine_out;
    app::LanRoom engine(true, engine_out);
    app::LoadProbe::note_engine_peer(engine, true);
    app::LoadProbe::arm(engine, 1, 2);
    const auto engine_sent = app::LoadProbe::take_sent(engine);
    int engine_agreement = 0;
    for (const auto& record : engine_sent)
        if (!record.empty() && record[0] == oa::netgame::presence_record_type)
            ++engine_agreement;
    OA_CHECK(engine_agreement == 1);
    OA_CHECK(!plain_sent.empty() && !engine_sent.empty());
    if (!plain_sent.empty() && !engine_sent.empty())
        OA_CHECK(plain_sent[0] == engine_sent[0]);
    std::printf(
        "lobby agreement is an engine record no capture can verify; sent %d when the peer has "
        "announced itself and %d otherwise\n",
        engine_agreement,
        plain_agreement
    );
}

void owed_lobby_behaviour() {
    std::printf("owed, not passed: 0x19 reject (count 0 in every capture)\n");
    std::printf("owed, not passed: colour contention between three machines\n");
    std::printf("owed, not passed: machine groups with more than two machines\n");
    std::printf("owed, not passed: seat and start assignment beyond seat 2\n");
    std::printf("owed, not passed: alliance 0x21\n");
    std::printf("owed, not passed: chat in play\n");
    std::printf("room gap, not passed: sending battle-room chat (the room has no send)\n");
    std::printf("room gap, not passed: team change (the room has no control)\n");
    std::printf("room gap, not passed: password (the room cannot host a locked game)\n");
    std::printf("owed, not passed: room refuses battle-room chat from an original peer\n");
}

} // namespace

int main() {
    ready_flags_store_the_count();
    equal_map_keeps_its_flags();
    check_tail();
    check_engine_agreement();
    owed_lobby_behaviour();
    if (failed())
        return oa::test::check_exit_status();
    const auto corpus = oa::test::kingdoms_corpus_directory();
    if (corpus.empty())
        oa::test::skip_test(
            "battle room captures", "set OA_KINGDOMS_CORPUS_DIR to the recordings directory"
        );
    const auto captures = corpus / "captures";
    const auto dir = captures / "2026-12-12-two-client-tcp";
    if (!std::filesystem::is_regular_file(dir / "host.pcap") ||
        !std::filesystem::is_regular_file(dir / "join.pcap"))
        oa::test::skip_test(
            "battle room captures",
            "captures/2026-12-12-two-client-tcp is not in the recordings directory"
        );
    std::vector<std::filesystem::path> scenarios;
    for (const auto& scenario : std::filesystem::directory_iterator(captures)) {
        if (scenario.is_directory())
            scenarios.push_back(scenario.path());
    }
    std::sort(scenarios.begin(), scenarios.end());
    OA_CHECK(scenarios.size() >= 5);
    for (const auto& scenario : scenarios) {
        Filed host_marks;
        Filed join_marks;
        OA_CHECK(read_capture(scenario / "host.pcap", host_marks));
        OA_CHECK(read_capture(scenario / "join.pcap", join_marks));
        check_start(host_marks);
        check_start(join_marks);
        std::printf(
            "match-start %s host-loaded %zu guest-loaded %zu\n",
            scenario.filename().string().c_str(),
            host_marks.host_sent[loaded].size(),
            host_marks.guest_sent[loaded].size()
        );
    }
    if (failed())
        return oa::test::check_exit_status();
    Filed host_file;
    Filed join_file;
    OA_CHECK(read_capture(dir / "host.pcap", host_file));
    OA_CHECK(read_capture(dir / "join.pcap", join_file));
    print_counts("host.pcap", host_file);
    print_counts("join.pcap", join_file);
    std::printf("battle-room capture parsed\n");
    std::fflush(stdout);
    if (failed())
        return oa::test::check_exit_status();
    OA_CHECK(same_room(host_file, join_file));
    if (failed())
        return oa::test::check_exit_status();
    play_host(host_file);
    if (failed())
        return oa::test::check_exit_status();
    play_guest(host_file);
    if (failed())
        return oa::test::check_exit_status();
    drive_load(host_file);
    if (failed())
        return oa::test::check_exit_status();
    // early: a reply went out when the request arrived; the recording repeats it later.
    // later: the recording retransmits a record the room had already sent.
    // reorder: the recording lists the group request before the coloured settings.
    // unlocked-settings: the room sent an unlocked game's settings (00 00 08) where
    // the capture has a locked game (3b 1c 0c). The room cannot host a locked game.
    // chat-tail: bytes the probe's send left after "hello". The room has no send.
    const LobbyExpect drives[] = {
        {"2026-12-12-two-client-tcp",
         "two-client",
         false,
         false,
         false,
         false,
         4,
         4,
         0,
         0,
         122,
         2,
         0,
         0,
         0,
         0},
        {"two-player-aramon", "room", false, false, false, false, 11, 11, 0, 0, 106, 0, 0, 0, 0, 0},
        {"chat",
         "chat and side change",
         true,
         false,
         true,
         false,
         19,
         19,
         0,
         0,
         32,
         0,
         0,
         0,
         236,
         241},
        {"team-change",
         "team change",
         true,
         true,
         true,
         false,
         45,
         45,
         0,
         0,
         84,
         0,
         0,
         0,
         138,
         132},
        {"password", "password", false, false, false, true, 45, 45, 0, 0, 84, 0, 12, 0, 0, 0},
    };
    for (const auto& expect : drives) {
        const auto folder = corpus / "captures" / expect.folder;
        if (!std::filesystem::is_regular_file(folder / "host.pcap") ||
            !std::filesystem::is_regular_file(folder / "join.pcap")) {
            std::printf("lobby missing %s\n", expect.folder);
            OA_CHECK(false);
            return oa::test::check_exit_status();
        }
        drive_lobby(folder, expect);
    }
    if (!failed())
        std::printf("battle-room capture ran\n");
    return oa::test::check_exit_status();
}
