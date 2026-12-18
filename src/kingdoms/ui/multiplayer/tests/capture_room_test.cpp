// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The battle room against the two-client capture. Each expected capture byte
// is the next unused recorded message. The ready-flag check uses the player
// count KingdomsPlayerInfo stores in the low nibble.

#include "oa/kingdoms/netgame/lobby/battle_room.hpp"
#include "oa/kingdoms/netgame/lobby/roster.hpp"
#include "oa/kingdoms/netgame/lobby/seats.hpp"
#include "oa/kingdoms/netgame/records.hpp"
#include "oa/test/check.hpp"
#include "oa/test/game_data.hpp"
#include "oa/test/pcap_records.hpp"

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
#include <string_view>
#include <utility>
#include <vector>

namespace {
using namespace oa::kingdoms;
namespace lobby = netgame::lobby;
namespace records = netgame::records;
namespace dplay = oa::netgame::dplay;

constexpr uint8_t chat = 0x05, loaded = 0x14, team = 0x15, colour_request = 0x16;
constexpr uint8_t colour_reply = 0x17, speed = 0x18, roster = 0x1c, roster_ack = 0x1d;
constexpr uint8_t setup = 0x1e, group_request = 0x1f, group_reply = 0x20, alliance = 0x21;
constexpr uint8_t reserved_loading = 0x22, load_state = 0x26, unit_names = 0x2d, file_record = 0x2e;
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

struct Filed {
    std::array<int, 256> count{};
    std::array<std::vector<std::vector<uint8_t>>, 256> host_sent;
    std::array<std::vector<std::vector<uint8_t>>, 256> guest_sent;
    /// Named records in capture order, true when the host machine sent them.
    std::vector<std::pair<bool, std::vector<uint8_t>>> order;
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
    oa::test::CaptureCounts counts;
    const auto layout = records::kingdoms_record_layout();
    auto deliver = [&](std::span<const uint8_t> payload, oa::test::CaptureFraming framing) {
        oa::test::split_capture_payload(
            payload, &layout, counts, framing, [&](std::span<const uint8_t> record) {
                on_record(source, record);
                return true;
            }
        );
    };
    if (ip[9] == udp) {
        if (destination < dplay::datagram_port_first || destination > dplay::datagram_port_last)
            return;
        const auto size = network_word(data, 4);
        if (size < 8 || size > data.size())
            return;
        deliver(data.subspan(8, size - 8), oa::test::CaptureFraming::datagram);
        return;
    }
    const std::size_t start = (data[12] >> 4) * 4u;
    if (start < 20 || start > data.size() || destination < dplay::stream_port_first ||
        destination > dplay::stream_port_last)
        return;
    deliver(data.subspan(start), oa::test::CaptureFraming::stream);
}

bool read_capture(const std::filesystem::path& path, Filed& filed) {
    std::ifstream in(path, std::ios::binary);
    if (!in)
        return false;
    const std::vector<uint8_t> bytes{std::istreambuf_iterator<char>(in), {}};
    constexpr std::size_t file_header = 24;
    constexpr std::size_t packet_header = 16;
    if (bytes.size() < file_header || oa::netgame::load_u32(bytes.data()) != oa::test::kPcapMagic)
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
    for (const auto& [source, record] : records) {
        if (record.empty())
            continue;
        const bool from_host = source == host_ip;
        const auto type = record[0];
        ++filed.count[type];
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

    uint32_t keep(std::span<const uint8_t> bytes) {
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
        delivery.hooks.directed = [](
                                      void* ctx, uint32_t, uint32_t, std::span<const uint8_t> bytes
                                  ) { return static_cast<Room*>(ctx)->keep(bytes); };
        delivery.hooks.enqueue = [](void* ctx, uint32_t, std::span<const uint8_t> bytes) {
            return static_cast<Room*>(ctx)->keep(bytes);
        };
        delivery.hooks.flush = [](void*, uint32_t) {};
        delivery.hooks.progress = [](void*) -> uint8_t { return 0; };
        delivery.hooks.ready = [](void*, oa_ref32) -> uint8_t { return 1; };
        match.hooks.context = this;
        match.hooks.direct =
            [](void* ctx, uint32_t, uint32_t, std::span<const uint8_t> bytes, records::Delivery) {
                return static_cast<Room*>(ctx)->keep(bytes);
            };
        match.hooks.broadcast =
            [](void* ctx, uint32_t, std::span<const uint8_t> bytes, records::Delivery) {
                return static_cast<Room*>(ctx)->keep(bytes);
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
    // A grouped guest does not make the host ask for a machine number. The
    // capture has no host group request. The seat is ungrouped again before
    // the guest's own requests arrive.
    room.game.players[1].group = 1;
    room.sent.clear();
    records::net_send_player_setup(room.match);
    accept_sent(room, tape, true, 1);
    room.game.players[1].group = 0;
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

} // namespace

int main() {
    ready_flags_store_the_count();
    equal_map_keeps_its_flags();
    if (failed())
        return oa::test::check_exit_status();
    const auto corpus = oa::test::kingdoms_corpus_directory();
    if (corpus.empty())
        oa::test::skip_test(
            "battle room captures", "set OA_KINGDOMS_CORPUS_DIR to the recordings directory"
        );
    const auto dir = corpus / "captures" / "2026-12-12-two-client-tcp";
    if (!std::filesystem::is_regular_file(dir / "host.pcap") ||
        !std::filesystem::is_regular_file(dir / "join.pcap"))
        oa::test::skip_test(
            "battle room captures",
            "captures/2026-12-12-two-client-tcp is not in the recordings directory"
        );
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
    if (!failed())
        std::printf("battle-room capture ran\n");
    return oa::test::check_exit_status();
}
