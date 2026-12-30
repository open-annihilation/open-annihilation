// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Kingdoms sessions, delivery and player management on an in-memory network.

#include "oa/kingdoms/core/net.h"
#include "oa/netgame/transport/session.hpp"
#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"

#include <array>
#include <cstddef>
#include <cstring>
#include <memory>
#include <span>
#include <stdint.h>
#include <string_view>
#include <vector>

namespace {

namespace net = oa::netgame;
namespace dp = net::dplay;
namespace session = net::session;
using oa::kingdoms::KingdomsNetSession;

// clang-format off
inline constexpr oa::test::ReferenceCases reference_file{"src/kingdoms/netgame/transport/tests/cases/session_test.txt"};

enum NetInitMultiplayerBuffer : int8_t { net_init_multiplayer_state, net_init_multiplayer_identity, net_init_multiplayer_application, net_init_multiplayer_provider, net_init_multiplayer_methods, net_init_multiplayer_endpoint };

struct NetInitMultiplayerCase {
    oa::test::Ref session{};
    oa::test::Ref service{};
    oa::test::Ref game{};
    uint8_t application_guid[16]{};
    uint32_t delivery{};
    uint8_t result{};
    bool delivery_written{};
    uint32_t delivery_after{};
    /// Index into net_init_multiplayer_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into net_init_multiplayer_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum NetInitMultiplayerCalled : uint8_t { net_init_multiplayer_calls_open, net_init_multiplayer_calls_query };

inline const auto& net_init_multiplayer_cases = reference_file.cases<NetInitMultiplayerCase, 3>("net_init_multiplayer");
inline const auto& net_init_multiplayer_changes = reference_file.changes<51>("net_init_multiplayer");
inline const auto& net_init_multiplayer_calls = reference_file.calls<NetInitMultiplayerCalled, 3, 5>("net_init_multiplayer");


enum NetJoinSessionBuffer : int8_t { net_join_session_state, net_join_session_provider, net_join_session_methods, net_join_session_reply };

struct NetJoinSessionCase {
    oa::test::Ref session{};
    uint32_t part_a{};
    uint32_t part_b{};
    uint32_t part_c{};
    uint32_t part_d{};
    oa::test::Ref state_active{};
    uint8_t state_application[16]{};
    uint32_t state_limit{};
    uint32_t state_flags{};
    uint8_t reply_instance[16]{};
    uint32_t result{};
    /// Index into net_join_session_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into net_join_session_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum NetJoinSessionCalled : uint8_t { net_join_session_calls_request, net_join_session_calls_lookup, net_join_session_calls_allocate, net_join_session_calls_release };

inline const auto& net_join_session_cases = reference_file.cases<NetJoinSessionCase, 4>("net_join_session");
inline const auto& net_join_session_changes = reference_file.changes<105>("net_join_session");
inline const auto& net_join_session_calls = reference_file.calls<NetJoinSessionCalled, 3, 8>("net_join_session");


enum NetPasswordRequiredBuffer : int8_t { net_password_required_state, net_password_required_connection, net_password_required_description };

struct NetPasswordRequiredCase {
    oa::test::Ref session{};
    uint32_t state_flags{};
    oa::test::Ref state_lobby{};
    uint32_t description_flags{};
    uint32_t result{};
};

inline const auto& net_password_required_cases = reference_file.cases<NetPasswordRequiredCase, 6>("net_password_required");


enum NetLeaveSessionBuffer : int8_t { net_leave_session_state, net_leave_session_provider, net_leave_session_methods };

struct NetLeaveSessionCase {
    oa::test::Ref session{};
    oa::test::Ref state_active{};
    uint32_t result{};
    /// Index into net_leave_session_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum NetLeaveSessionCalled : uint8_t { net_leave_session_calls_request };

inline const auto& net_leave_session_cases = reference_file.cases<NetLeaveSessionCase, 2>("net_leave_session");
inline const auto& net_leave_session_calls = reference_file.calls<NetLeaveSessionCalled, 1, 1>("net_leave_session");

// clang-format on

/// Replays a case's byte changes on the initial contents of one output buffer.
template <class Case, class Change, size_t N>
void apply_changes(
    const Case& c,
    const Change (&changes)[N],
    int8_t buffer,
    std::span<uint8_t> bytes,
    size_t start = 0
) {
    for (const auto& change : std::span(changes).subspan(c.first_change, c.change_count)) {
        if (change.buffer != buffer)
            continue;
        const size_t index = change.offset - start;
        OA_CHECK(index < bytes.size());
        if (index < bytes.size())
            bytes[index] = change.value;
    }
}

/// Sets up an idle engine and the session used for the Kingdoms game list.
struct Room {
    std::unique_ptr<dp::Engine> engine{std::make_unique<dp::Engine>()};
    session::Session state{};

    /// Binds the engine only for a session with an active connection.
    explicit Room(bool connected, const dp::EngineIo& io = {}) {
        dp::engine_init(engine.get(), {}, io);
        net::WireRules rules{};
        OA_CHECK(
            net::parse_application_guid(
                "{B2820763-1BF1-11D2-949A-00104B1FAC10}", rules.application_guid.data()
            )
        );
        rules.session_flags = OA_KINGDOMS_NET_DESC_FLAGS;
        rules.join_version_word = 0x11;
        rules.join_version_mark = 0;
        session::session_init_multiplay(&state, {connected ? engine.get() : nullptr}, {});
        session::session_use_rules(&state, rules);
    }

    /// Seats one local player and one guest for calls that take player ids.
    void seat_players() {
        engine->state = dp::EngineState::open_host;
        auto& local = engine->players[0];
        local.used = local.local = true;
        local.info.id = 41;
        auto& guest = engine->players[1];
        guest.used = true;
        guest.info.id = 42;
        guest.info.system_id = 40;
        auto& remote = engine->players[2];
        remote.used = true;
        remote.info.id = 40;
        remote.info.flags = dp::player_flag::system_player;
    }
};

/// Checks binding, the application identity and the initial delivery setting.
void check_initialization() {
    for (const auto& c : net_init_multiplayer_cases) {
        auto engine = std::make_unique<dp::Engine>();
        dp::engine_init(engine.get(), {}, {});
        const auto calls =
            std::span(net_init_multiplayer_calls).subspan(c.first_call, c.call_count);
        const bool bound = calls.back().called == net_init_multiplayer_calls_query &&
                           calls.back().result.offset == 0;
        std::array<uint8_t, sizeof(KingdomsNetSession)> expected{};
        apply_changes(c, net_init_multiplayer_changes, net_init_multiplayer_state, expected);
        session::Session state{};
        state.guaranteed = c.delivery != 0;
        dp::Guid app{};
        std::memcpy(app.bytes, c.application_guid, 16);
        session::session_init_multiplay(&state, {bound ? engine.get() : nullptr}, app);
        OA_CHECK(static_cast<uint8_t>(state.initialized) == c.result);
        OA_CHECK(static_cast<uint32_t>(state.guaranteed) == c.delivery_after);
        OA_CHECK(
            std::memcmp(
                state.application.bytes,
                expected.data() + offsetof(KingdomsNetSession, application_guid),
                16
            ) == 0
        );
        OA_CHECK(state.backend.engine == (bound ? engine.get() : nullptr));
    }
}

/// Checks the description even when the requested game is no longer listed.
void check_join() {
    for (const auto& c : net_join_session_cases) {
        Room room(c.state_active.buffer == net_join_session_provider);
        auto& state = room.state;
        auto& engine = *room.engine;
        dp::Guid instance{};
        net::store_u32(instance.bytes, c.part_a);
        net::store_u32(instance.bytes + 4, c.part_b);
        net::store_u32(instance.bytes + 8, c.part_c);
        net::store_u32(instance.bytes + 12, c.part_d);
        OA_CHECK(std::memcmp(state.application.bytes, c.state_application, 16) == 0);
        state.desc.flags = c.state_flags;
        state.desc.max_players = c.state_limit;
        // A listed game answers the join on the first service pass.
        if (c.call_count >= 2) {
            engine.session_count = 1;
            engine.sessions[0].instance = instance;
            const auto& response = net_join_session_calls[c.first_call + c.call_count - 1];
            const bool refreshed = response.called == net_join_session_calls_release;
            std::memcpy(
                engine.sessions[0].desc.instance_guid,
                refreshed ? c.reply_instance : instance.bytes,
                16
            );
            engine.io.send_stream = [](void*, const dp::Address&, const uint8_t*, size_t) {
                return true;
            };
            state.backend.context = &engine;
            state.backend.pump = [](void* context, uint32_t) {
                auto& peer = *static_cast<dp::Engine*>(context);
                peer.state = dp::EngineState::open_client;
                peer.request_pending = false;
            };
        }
        OA_CHECK(static_cast<uint32_t>(session::session_join_game(&state, instance)) == c.result);
        if (c.call_count) {
            const auto& open = net_join_session_calls[c.first_call];
            OA_CHECK(session::session_last_join_result(&state) == open.result.offset);
            OA_CHECK(open.arguments[1].offset == offsetof(KingdomsNetSession, desc_size));
        }
        std::array<uint8_t, 80> expected{}, actual{};
        constexpr size_t start = offsetof(KingdomsNetSession, desc_size);
        net::store_u32(
            expected.data() + (offsetof(KingdomsNetSession, desc_flags) - start), c.state_flags
        );
        net::store_u32(
            expected.data() + (offsetof(KingdomsNetSession, desc_max_players) - start),
            c.state_limit
        );
        apply_changes(c, net_join_session_changes, net_join_session_state, expected, start);
        if (!c.call_count) {
            OA_CHECK(state.desc.flags == c.state_flags);
            OA_CHECK(state.desc.max_players == c.state_limit);
            OA_CHECK(std::memcmp(state.desc.application_guid, c.state_application, 16) == 0);
        } else {
            OA_CHECK(
                net::encode_session_desc(state.desc, actual.data(), actual.size()) ==
                net::WireError::ok
            );
            OA_CHECK(actual == expected);
        }
    }
}

/// Checks both sources for the password flag with conflicting descriptions.
void check_password() {
    for (const auto& c : net_password_required_cases) {
        Room room(c.state_lobby.buffer == net_password_required_connection);
        room.state.desc.flags = c.state_flags;
        room.engine->desc.flags = c.description_flags;
        OA_CHECK(session::session_password_required(&room.state) == (c.result != 0));
    }
}

/// Checks closing a running game and leaving an already closed one.
void check_leave() {
    for (const auto& c : net_leave_session_cases) {
        Room room(c.state_active.buffer == net_leave_session_provider);
        if (room.state.initialized)
            room.seat_players();
        uint32_t pumps{};
        room.state.backend.context = &pumps;
        room.state.backend.pump = [](void* context, uint32_t wait) {
            OA_CHECK(wait == 0);
            ++*static_cast<uint32_t*>(context);
        };
        OA_CHECK(static_cast<uint32_t>(session::session_quit_game(&room.state)) == c.result);
        OA_CHECK(pumps == c.call_count);
        OA_CHECK(room.engine->state == dp::EngineState::idle);
        OA_CHECK(dp::engine_find_player(room.engine.get(), 41) == nullptr);
        if (c.call_count)
            OA_CHECK(net_leave_session_calls[c.first_call].result.offset == 0);
    }
}

// clang-format off
struct NetSetGuaranteedPacketsCase {
    uint32_t setting{};
    uint32_t delivery{};
    uint32_t result{};
    bool delivery_written{};
    uint32_t delivery_after{};
};

inline const auto& net_set_guaranteed_packets_cases = reference_file.cases<NetSetGuaranteedPacketsCase, 4>("net_set_guaranteed_packets");


struct NetGuaranteedPacketsCase {
    uint32_t delivery{};
    uint32_t result{};
};

inline const auto& net_guaranteed_packets_cases = reference_file.cases<NetGuaranteedPacketsCase, 2>("net_guaranteed_packets");


enum NetSendPacketBuffer : int8_t { net_send_packet_state, net_send_packet_provider, net_send_packet_methods, net_send_packet_packet };

struct NetSendPacketCase {
    oa::test::Ref session{};
    uint32_t sender{};
    uint32_t target{};
    oa::test::Ref payload{};
    uint32_t size{};
    oa::test::Ref state_active{};
    uint8_t packet_content[4]{};
    uint32_t delivery{};
    uint32_t result{};
    /// Index into net_send_packet_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum NetSendPacketCalled : uint8_t { net_send_packet_calls_request };

inline const auto& net_send_packet_cases = reference_file.cases<NetSendPacketCase, 5>("net_send_packet");
inline const auto& net_send_packet_calls = reference_file.calls<NetSendPacketCalled, 6, 4>("net_send_packet");


enum NetSendPacketGuaranteedBuffer : int8_t { net_send_packet_guaranteed_state, net_send_packet_guaranteed_provider, net_send_packet_guaranteed_methods, net_send_packet_guaranteed_packet };

struct NetSendPacketGuaranteedCase {
    oa::test::Ref session{};
    uint32_t sender{};
    uint32_t target{};
    oa::test::Ref payload{};
    uint32_t size{};
    oa::test::Ref state_active{};
    uint8_t packet_content[4]{};
    uint32_t delivery{};
    uint32_t result{};
    /// Index into net_send_packet_guaranteed_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum NetSendPacketGuaranteedCalled : uint8_t { net_send_packet_guaranteed_calls_request };

inline const auto& net_send_packet_guaranteed_cases = reference_file.cases<NetSendPacketGuaranteedCase, 5>("net_send_packet_guaranteed");
inline const auto& net_send_packet_guaranteed_calls = reference_file.calls<NetSendPacketGuaranteedCalled, 6, 4>("net_send_packet_guaranteed");


enum NetReceivePacketBuffer : int8_t { net_receive_packet_state, net_receive_packet_provider, net_receive_packet_methods, net_receive_packet_packet, net_receive_packet_capacity };

struct NetReceivePacketCase {
    const char* name{};
    oa::test::Ref session{};
    oa::test::Ref dest{};
    oa::test::Ref length{};
    oa::test::Ref state_active{};
    uint32_t state_sender{};
    uint32_t state_target{};
    uint32_t capacity_size{};
    uint32_t result{};
    /// Index into net_receive_packet_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into net_receive_packet_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum NetReceivePacketCalled : uint8_t { net_receive_packet_calls_request };

inline const auto& net_receive_packet_cases = reference_file.cases<NetReceivePacketCase, 4>("net_receive_packet");
inline const auto& net_receive_packet_changes = reference_file.changes<8>("net_receive_packet");
inline const auto& net_receive_packet_calls = reference_file.calls<NetReceivePacketCalled, 6, 3>("net_receive_packet");

// clang-format on

/// Checks both transitions and setting the same delivery mode twice.
void check_delivery_mode() {
    for (const auto& c : net_set_guaranteed_packets_cases) {
        session::Session state{};
        state.guaranteed = c.delivery != 0;
        const auto previous = session::session_set_guaranteed(&state, c.setting != 0);
        OA_CHECK(static_cast<uint32_t>(previous) == c.result);
        const auto expected = c.delivery_written ? c.delivery_after : c.delivery;
        OA_CHECK(static_cast<uint32_t>(state.guaranteed) == expected);
    }
    for (const auto& c : net_guaranteed_packets_cases) {
        session::Session state{};
        session::session_set_guaranteed(&state, c.delivery != 0);
        OA_CHECK(static_cast<uint32_t>(state.guaranteed) == c.result);
    }
}

/// Captures the complete message before the engine reuses its storage.
struct Transmission {
    uint32_t count{};
    bool stream{};
    std::vector<uint8_t> bytes{};

    /// Accepts a datagram or an ordered stream message.
    template <bool reliable>
    static bool send(void* context, const dp::Address&, const uint8_t* data, size_t size) {
        auto& sent = *static_cast<Transmission*>(context);
        ++sent.count;
        sent.stream = reliable;
        sent.bytes.assign(data, data + size);
        return true;
    }
};

/// Checks the path, both player ids, and all payload bytes on the wire.
template <class Case, class Call, size_t N>
void check_send(const Case& c, const Call (&calls)[N], bool force) {
    Transmission sent{};
    Room room(
        c.state_active.buffer >= 0, {&sent, Transmission::send<true>, Transmission::send<false>}
    );
    room.seat_players();
    session::session_set_guaranteed(&room.state, c.delivery != 0);
    const auto wire = session::session_transport(&room.state);
    const uint32_t status =
        force ? wire.send(
                    wire.context,
                    c.sender,
                    c.target,
                    net::send_flag_guaranteed,
                    c.packet_content,
                    c.size
                )
              : session::session_send(&room.state, c.sender, c.target, c.packet_content, c.size);
    OA_CHECK(status == c.result);
    OA_CHECK(room.state.guaranteed == (c.delivery != 0));
    if (c.call_count)
        OA_CHECK(status == calls[c.first_call].result.offset);
    if (c.result) {
        OA_CHECK(sent.count == 0);
        return;
    }
    OA_CHECK(sent.count == 1);
    const auto& args = calls[c.first_call].arguments;
    OA_CHECK(static_cast<int64_t>(sent.stream) == args[3].offset);
    dp::DataMessage message{};
    if (sent.stream) {
        OA_CHECK(
            dp::decode_stream_data(sent.bytes.data(), sent.bytes.size(), &message) ==
            dp::ParseError::ok
        );
    } else {
        OA_CHECK(sent.bytes.size() >= 8);
        if (sent.bytes.size() < 8)
            return;
        message = {
            net::load_u32(sent.bytes.data()),
            net::load_u32(sent.bytes.data() + 4),
            sent.bytes.data() + 8,
            sent.bytes.size() - 8
        };
    }
    OA_CHECK(message.from_id == args[1].offset);
    OA_CHECK(message.to_id == args[2].offset);
    OA_CHECK(message.payload_size == static_cast<size_t>(args[5].offset));
    OA_CHECK(message.payload_size == sizeof c.packet_content);
    if (message.payload_size == sizeof c.packet_content)
        OA_CHECK(std::memcmp(message.payload, c.packet_content, message.payload_size) == 0);
}

/// Checks that a short read leaves the packet queued for another receive.
void check_receive() {
    for (const auto& c : net_receive_packet_cases) {
        Room room(c.state_active.buffer == net_receive_packet_provider);
        room.seat_players();
        room.state.recv_from = c.state_sender;
        room.state.recv_to = c.state_target;
        auto& engine = *room.engine;
        const bool queued = c.call_count && net_receive_packet_calls[c.first_call].result.offset !=
                                                dp::result::no_messages;
        if (queued) {
            engine.players[1].local = true;
            const uint8_t data[]{18, 52, 86, 120};
            OA_CHECK(session::session_send(&room.state, 41, 42, data, sizeof data) == 0);
        }
        uint32_t size = c.capacity_size;
        std::array<uint8_t, 8> packet{}, expected{};
        packet.fill(0xa5);
        expected = packet;
        std::array<uint8_t, 4> length{};
        net::store_u32(length.data(), size);
        std::array<uint8_t, sizeof(KingdomsNetSession)> state{};
        constexpr auto sender = offsetof(KingdomsNetSession, receive_from);
        constexpr auto target = offsetof(KingdomsNetSession, receive_to);
        net::store_u32(state.data() + sender, c.state_sender);
        net::store_u32(state.data() + target, c.state_target);
        apply_changes(c, net_receive_packet_changes, net_receive_packet_state, state);
        apply_changes(c, net_receive_packet_changes, net_receive_packet_packet, expected);
        apply_changes(c, net_receive_packet_changes, net_receive_packet_capacity, length);
        OA_CHECK(session::session_receive(&room.state, packet.data(), &size) == c.result);
        OA_CHECK(size == net::load_u32(length.data()));
        OA_CHECK(packet == expected);
        OA_CHECK(room.state.recv_from == net::load_u32(state.data() + sender));
        OA_CHECK(room.state.recv_to == net::load_u32(state.data() + target));
        if (c.call_count) {
            const auto& call = net_receive_packet_calls[c.first_call];
            OA_CHECK(call.arguments[3].offset == net::receive_flag_all);
            OA_CHECK(call.arguments[1].offset == sender);
            OA_CHECK(call.arguments[2].offset == target);
            if (call.result.offset == dp::result::buffer_too_small) {
                OA_CHECK(engine.queue_count == 1);
                const auto& retry = net_receive_packet_cases[3];
                size = retry.capacity_size;
                OA_CHECK(
                    session::session_receive(&room.state, packet.data(), &size) == retry.result
                );
                apply_changes(
                    retry, net_receive_packet_changes, net_receive_packet_packet, expected
                );
                OA_CHECK(packet == expected);
            }
            OA_CHECK(engine.queue_count == 0);
        }
    }
}

// clang-format off
enum NetAddPlayerBuffer : int8_t { net_add_player_state, net_add_player_provider, net_add_player_methods, net_add_player_output, net_add_player_brief, net_add_player_full, net_add_player_tag };

struct NetAddPlayerCase {
    const char* name{};
    oa::test::Ref session{};
    oa::test::Ref id{};
    oa::test::Ref short_name{};
    oa::test::Ref long_name{};
    oa::test::Ref password{};
    uint16_t word{};
    uint16_t mark{};
    oa::test::Ref state_active{};
    uint8_t brief_text[20]{};
    uint8_t full_text[20]{};
    uint8_t tag_text[20]{};
    uint8_t result{};
    /// Index into net_add_player_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into net_add_player_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum NetAddPlayerCalled : uint8_t { net_add_player_calls_request };

inline const auto& net_add_player_cases = reference_file.cases<NetAddPlayerCase, 4>("net_add_player");
inline const auto& net_add_player_changes = reference_file.changes<96>("net_add_player");
inline const auto& net_add_player_calls = reference_file.calls<NetAddPlayerCalled, 7, 3>("net_add_player");

enum NetRemovePlayerBuffer : int8_t { net_remove_player_state, net_remove_player_provider, net_remove_player_methods };

struct NetRemovePlayerCase {
    oa::test::Ref session{};
    uint32_t player{};
    oa::test::Ref state_active{};
    uint8_t result{};
    /// Index into net_remove_player_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum NetRemovePlayerCalled : uint8_t { net_remove_player_calls_request };

inline const auto& net_remove_player_cases = reference_file.cases<NetRemovePlayerCase, 3>("net_remove_player");
inline const auto& net_remove_player_calls = reference_file.calls<NetRemovePlayerCalled, 2, 2>("net_remove_player");


enum NetGetPlayerNameBuffer : int8_t { net_get_player_name_state, net_get_player_name_provider, net_get_player_name_methods, net_get_player_name_names_out, net_get_player_name_capacity };

struct NetGetPlayerNameCase {
    oa::test::Ref session{};
    uint32_t player{};
    oa::test::Ref names{};
    oa::test::Ref length{};
    oa::test::Ref state_active{};
    uint32_t capacity_size{};
    uint32_t result{};
    /// Index into net_get_player_name_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into net_get_player_name_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum NetGetPlayerNameCalled : uint8_t { net_get_player_name_calls_request };

inline const auto& net_get_player_name_cases = reference_file.cases<NetGetPlayerNameCase, 3>("net_get_player_name");
inline const auto& net_get_player_name_changes = reference_file.changes<14>("net_get_player_name");
inline const auto& net_get_player_name_calls = reference_file.calls<NetGetPlayerNameCalled, 4, 2>("net_get_player_name");


enum NetSetPlayerNameBuffer : int8_t { net_set_player_name_state, net_set_player_name_provider, net_set_player_name_methods, net_set_player_name_names_in, net_set_player_name_brief, net_set_player_name_full };

struct NetSetPlayerNameCase {
    oa::test::Ref session{};
    uint32_t player{};
    oa::test::Ref names{};
    uint32_t flags{};
    oa::test::Ref state_active{};
    uint32_t names_in_size{};
    oa::test::Ref names_in_short_name{};
    oa::test::Ref names_in_long_name{};
    uint8_t brief_text[12]{};
    uint8_t full_text[12]{};
    uint32_t result{};
    /// Index into net_set_player_name_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum NetSetPlayerNameCalled : uint8_t { net_set_player_name_calls_request };

inline const auto& net_set_player_name_cases = reference_file.cases<NetSetPlayerNameCase, 2>("net_set_player_name");
inline const auto& net_set_player_name_calls = reference_file.calls<NetSetPlayerNameCalled, 4, 2>("net_set_player_name");


enum NetSetPlayerDataBuffer : int8_t { net_set_player_data_state, net_set_player_data_provider, net_set_player_data_methods, net_set_player_data_payload };

struct NetSetPlayerDataCase {
    oa::test::Ref session{};
    uint32_t player{};
    oa::test::Ref source{};
    uint32_t size{};
    oa::test::Ref state_active{};
    uint8_t payload_content[4]{};
    uint32_t result{};
    /// Index into net_set_player_data_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum NetSetPlayerDataCalled : uint8_t { net_set_player_data_calls_request };

inline const auto& net_set_player_data_cases = reference_file.cases<NetSetPlayerDataCase, 2>("net_set_player_data");
inline const auto& net_set_player_data_calls = reference_file.calls<NetSetPlayerDataCalled, 5, 2>("net_set_player_data");


enum NetGetPlayerDataBuffer : int8_t { net_get_player_data_state, net_get_player_data_provider, net_get_player_data_methods, net_get_player_data_payload, net_get_player_data_capacity };

struct NetGetPlayerDataCase {
    oa::test::Ref session{};
    uint32_t player{};
    oa::test::Ref dest{};
    oa::test::Ref length{};
    oa::test::Ref state_active{};
    uint32_t capacity_size{};
    uint32_t result{};
    /// Index into net_get_player_data_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into net_get_player_data_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum NetGetPlayerDataCalled : uint8_t { net_get_player_data_calls_request };

inline const auto& net_get_player_data_cases = reference_file.cases<NetGetPlayerDataCase, 3>("net_get_player_data");
inline const auto& net_get_player_data_changes = reference_file.changes<5>("net_get_player_data");
inline const auto& net_get_player_data_calls = reference_file.calls<NetGetPlayerDataCalled, 5, 2>("net_get_player_data");


enum NetEnumeratePlayersBuffer : int8_t { net_enumerate_players_state, net_enumerate_players_provider, net_enumerate_players_methods };

struct NetEnumeratePlayersCase {
    oa::test::Ref session{};
    uint32_t instance{};
    uint32_t visitor{};
    uint32_t context{};
    uint32_t flags{};
    oa::test::Ref state_active{};
    uint32_t result{};
    /// Index into net_enumerate_players_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum NetEnumeratePlayersCalled : uint8_t { net_enumerate_players_calls_request };

inline const auto& net_enumerate_players_cases = reference_file.cases<NetEnumeratePlayersCase, 2>("net_enumerate_players");
inline const auto& net_enumerate_players_calls = reference_file.calls<NetEnumeratePlayersCalled, 5, 1>("net_enumerate_players");

// clang-format on

/// Reads a terminated name or tag from one case.
const char* text(const uint8_t* bytes) {
    return reinterpret_cast<const char*>(bytes);
}

/// Checks the two fixed-width names and the tag and version words given to player creation.
void check_add_player() {
    // The data argument of each create request, including the rejected request.
    constexpr uint8_t join_blocks[][21]{
        {0x73, 0x77, 0x61, 0x6e, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
         0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x11, 0x00, 0x00, 0x00},
        {0x39, 0x38, 0x37, 0x36, 0x35, 0x34, 0x33, 0x32, 0x31, 0x30, 0x39,
         0x38, 0x37, 0x36, 0x35, 0x34, 0x00, 0xcd, 0xab, 0x54, 0x76},
        {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
         0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x11, 0x00, 0x00, 0x00},
    };
    for (const auto& c : net_add_player_cases) {
        Room room(c.state_active.buffer == net_add_player_provider);
        auto& state = room.state;
        if (state.initialized)
            OA_CHECK(session::session_create_game(&state, "Room", "", 0, 0, 0, 0));
        if (c.call_count &&
            net_add_player_calls[c.first_call].result.offset == dp::result::cant_create_player) {
            room.engine->desc.max_players = 1;
            uint32_t existing{};
            OA_CHECK(session::session_add_player(&state, &existing, "One", "One", "", 17, 0));
        }
        std::array<uint8_t, 32> expected{};
        expected.fill(0xaa);
        std::memset(state.player_long_name, 0xaa, 16);
        std::memset(state.player_short_name, 0xaa, 16);
        apply_changes(
            c,
            net_add_player_changes,
            net_add_player_state,
            expected,
            sizeof(KingdomsNetSession::session_name)
        );
        uint32_t id{};
        const bool created = session::session_add_player(
            &state, &id, text(c.brief_text), text(c.full_text), text(c.tag_text), c.word, c.mark
        );
        OA_CHECK(static_cast<uint8_t>(created) == c.result);
        OA_CHECK(std::memcmp(state.player_long_name, expected.data(), 16) == 0);
        OA_CHECK(std::memcmp(state.player_short_name, expected.data() + 16, 16) == 0);
        if (!created) {
            OA_CHECK(id == 0);
            continue;
        }
        const auto* player = dp::engine_find_player(room.engine.get(), id);
        OA_CHECK(player != nullptr);
        if (!player)
            continue;
        const auto& call = net_add_player_calls[c.first_call];
        OA_CHECK(player->info.data_size == call.arguments[5].offset);
        OA_CHECK(std::memcmp(player->info.data, join_blocks[c.first_call], 21) == 0);
        OA_CHECK(std::strcmp(player->info.short_name, text(c.brief_text)) == 0);
        OA_CHECK(std::strcmp(player->info.long_name, text(c.full_text)) == 0);
    }
}

/// Checks the result and the roster after removing a player.
void check_remove_player() {
    for (const auto& c : net_remove_player_cases) {
        Room room(c.state_active.buffer == net_remove_player_provider);
        room.seat_players();
        const auto result = session::session_remove_player(&room.state, c.player);
        OA_CHECK((result == 0) == c.result);
        if (c.call_count)
            OA_CHECK(result == net_remove_player_calls[c.first_call].result.offset);
        OA_CHECK((dp::engine_find_player(room.engine.get(), 41) == nullptr) == c.result);
        OA_CHECK(dp::engine_find_player(room.engine.get(), 42) != nullptr);
    }
}

/// Checks player data updates and the bytes available to a reader.
void check_player_data() {
    for (const auto& c : net_set_player_data_cases) {
        Room room(true);
        room.seat_players();
        const auto result =
            dp::engine_set_player_data(room.engine.get(), c.player, c.payload_content, c.size);
        const auto& call = net_set_player_data_calls[c.first_call];
        OA_CHECK(result == call.result.offset);
        OA_CHECK((result == 0) == c.result);
        const auto& info = room.engine->players[0].info;
        if (c.result) {
            OA_CHECK(info.data_size == call.arguments[3].offset);
            OA_CHECK(std::memcmp(info.data, c.payload_content, sizeof c.payload_content) == 0);
        } else {
            OA_CHECK(info.data_size == 0);
        }
    }
    for (const auto& c : net_get_player_data_cases) {
        Room room(c.state_active.buffer == net_get_player_data_provider);
        if (room.state.initialized) {
            room.seat_players();
            const uint8_t payload[]{18, 52, 86, 120};
            OA_CHECK(
                dp::engine_set_player_data(room.engine.get(), 41, payload, sizeof payload) == 0
            );
        }
        const auto* player = dp::engine_find_player(room.engine.get(), c.player);
        OA_CHECK((player != nullptr) == c.result);
        if (c.call_count)
            OA_CHECK(
                (player != nullptr) == (net_get_player_data_calls[c.first_call].result.offset == 0)
            );
        if (!player)
            continue;
        std::array<uint8_t, 8> expected{};
        std::array<uint8_t, 4> length{};
        net::store_u32(length.data(), c.capacity_size);
        apply_changes(c, net_get_player_data_changes, net_get_player_data_payload, expected);
        apply_changes(c, net_get_player_data_changes, net_get_player_data_capacity, length);
        OA_CHECK(player->info.data_size == net::load_u32(length.data()));
        OA_CHECK(player->info.data_size <= expected.size());
        if (player->info.data_size <= expected.size())
            OA_CHECK(std::memcmp(player->info.data, expected.data(), player->info.data_size) == 0);
    }
}

/// Checks both names after a rename and on an unknown player.
void check_player_names() {
    for (const auto& c : net_set_player_name_cases) {
        Room room(true);
        room.seat_players();
        const auto status = dp::engine_set_player_name(
            room.engine.get(), c.player, text(c.brief_text), text(c.full_text)
        );
        OA_CHECK(status == c.result);
        OA_CHECK(status == net_set_player_name_calls[c.first_call].result.offset);
        const auto& info = room.engine->players[0].info;
        OA_CHECK(std::strcmp(info.short_name, c.result ? "" : text(c.brief_text)) == 0);
        OA_CHECK(std::strcmp(info.long_name, c.result ? "" : text(c.full_text)) == 0);
    }
    for (const auto& c : net_get_player_name_cases) {
        Room room(c.state_active.buffer == net_get_player_name_provider);
        room.seat_players();
        OA_CHECK(dp::engine_set_player_name(room.engine.get(), 41, "Rook", "Dark Rook") == 0);
        char brief[64]{}, full[64]{};
        const auto result =
            session::session_get_player_name(&room.state, c.player, brief, full, c.capacity_size);
        OA_CHECK(result == c.result);
        if (c.call_count)
            OA_CHECK(result == net_get_player_name_calls[c.first_call].result.offset);
        if (result == 0) {
            std::array<uint8_t, 64> names{};
            std::array<uint8_t, 4> length{};
            net::store_u32(length.data(), c.capacity_size);
            apply_changes(c, net_get_player_name_changes, net_get_player_name_names_out, names);
            apply_changes(c, net_get_player_name_changes, net_get_player_name_capacity, length);
            constexpr size_t header = dp::system_message::name_bytes;
            OA_CHECK(
                header + std::strlen(brief) + std::strlen(full) + 2 == net::load_u32(length.data())
            );
            const std::string_view expected_short(text(names.data() + header));
            OA_CHECK(expected_short == brief);
            OA_CHECK(
                std::string_view(text(names.data() + header + expected_short.size() + 1)) == full
            );
        }
    }
}

/// Checks that only the remote guest reaches the visitor.
void check_roster() {
    for (const auto& c : net_enumerate_players_cases) {
        Room room(c.state_active.buffer == net_enumerate_players_provider);
        room.seat_players();
        std::vector<uint32_t> seen;
        const auto result = session::session_enum_players(
            &room.state,
            [](void* context, uint32_t id) {
                static_cast<std::vector<uint32_t>*>(context)->push_back(id);
            },
            &seen
        );
        OA_CHECK(result == c.result);
        if (c.call_count) {
            OA_CHECK(result == net_enumerate_players_calls[c.first_call].result.offset);
            OA_CHECK(seen == std::vector<uint32_t>{42});
        } else {
            OA_CHECK(seen.empty());
        }
    }
}

} // namespace

int main() {
    check_initialization();
    check_join();
    check_password();
    check_leave();
    check_delivery_mode();
    for (const auto& c : net_send_packet_cases)
        check_send(c, net_send_packet_calls, false);
    for (const auto& c : net_send_packet_guaranteed_cases)
        check_send(c, net_send_packet_guaranteed_calls, true);
    check_receive();
    check_add_player();
    check_remove_player();
    check_player_data();
    check_player_names();
    check_roster();
    return oa::test::check_exit_status();
}
