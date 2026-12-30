// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

// The in-process relay the tunnel tests share. It listens on 127.0.0.1,
// speaks the server side of the handshake and forwards a data frame to the
// session whose overlay address is the frame's destination.
#include "oa/boneyards/tunnel.hpp"
#include "oa/boneyards/tunnel/hmac.hpp"
#include "oa/boneyards/tunnel/stream.hpp"
#include "oa/netgame/socket/stream_socket.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <optional>
#include <span>
#include <utility>
#include <vector>

namespace oa::boneyards::tunnel::test {

namespace tunnel = oa::boneyards::tunnel;

constexpr int io_rounds = 32;

/// One socket the relay owns. Closed when the relay drops it.
struct HeldSocket {
    intptr_t handle{oa::netgame::sock::invalid_socket};

    /// ~HeldSocket for the test relay.
    ~HeldSocket() { close(); }

    HeldSocket() = default;
    HeldSocket(const HeldSocket&) = delete;
    HeldSocket& operator=(const HeldSocket&) = delete;

    /// HeldSocket for the test relay.
    HeldSocket(HeldSocket&& other) noexcept : handle(other.handle) {
        other.handle = oa::netgame::sock::invalid_socket;
    }

    /// operator= for the test relay.
    HeldSocket& operator=(HeldSocket&& other) noexcept {
        if (this != &other) {
            close();
            handle = other.handle;
            other.handle = oa::netgame::sock::invalid_socket;
        }
        return *this;
    }

    /// close for the test relay.
    void close() { oa::netgame::sock::stream_close(&handle); }

    /// open for the test relay.
    bool open() const { return handle != oa::netgame::sock::invalid_socket; }

    /// adopt for the test relay.
    void adopt(intptr_t fd) {
        close();
        handle = fd;
    }
};

/// The relay's view of one client connection, before or after the handshake.
struct Conn {
    HeldSocket socket{};
    std::vector<uint8_t> inbound{};
    std::vector<uint8_t> outbound{};
    size_t sent{};
    bool pause_read{};
    bool authed{};
    std::array<uint8_t, tunnel::auth_nonce_bytes> nonce{};
    std::optional<size_t> session{};
};

/// Stream state that survives a dropped connection, keyed by overlay address.
struct Session {
    tunnel::OverlayIp overlay{};
    uint32_t key_id{};
    tunnel::Stream stream{};
    // Highest data sequence accepted from this client. A later sequence jumps
    // the frontier, which is the relay's rule. Sequence 0 is only an acknowledgement.
    uint64_t received{};
    std::optional<size_t> conn{};
    int handshakes{};
    std::vector<uint8_t> last_forward{};
    // Highest acknowledgement this client has advertised.
    uint64_t client_ack{};
    // Data records written to this client's connection.
    int forwarded{};
};

/// A data frame whose destination had no session yet.
struct HeldRecord {
    tunnel::OverlayIp destination{};
    std::vector<uint8_t> record{};
};

struct KnownKey {
    tunnel::OverlayIp overlay{};
    uint32_t key_id{};
    std::vector<uint8_t> key{};
};

enum class FrameRead : uint8_t { need_more, dropped, ready };

/// How the relay classified one inbound stream record.
///
/// Unlike the client, a sequence ahead of the frontier is accepted and the
/// frontier jumps to it. Sequence 0 is only an acknowledgement.
enum class ServerRecv : uint8_t { deliver, duplicate, bad };

/// Listens on 127.0.0.1 and forwards between authenticated sessions.
class TestRelay {
  public:

    ~TestRelay() = default;
    TestRelay() = default;
    TestRelay(const TestRelay&) = delete;
    TestRelay& operator=(const TestRelay&) = delete;

    /// listen for the test relay.
    bool listen() {
        char failure[160]{};
        uint16_t bound = 0;
        const intptr_t fd = oa::netgame::sock::stream_listen(
            oa::netgame::sock::Loopback::ipv4, 0, bound, failure, sizeof failure
        );
        if (fd == oa::netgame::sock::invalid_socket) {
            std::fprintf(stderr, "relay listen: %s\n", failure);
            return false;
        }
        listener_.adopt(fd);
        port_ = bound;
        return port_ != 0;
    }

    /// port for the test relay.
    uint16_t port() const { return port_; }

    /// add_key for the test relay.
    void add_key(tunnel::OverlayIp overlay, std::span<const uint8_t> key, uint32_t key_id) {
        KnownKey known;
        known.overlay = overlay;
        known.key_id = key_id;
        known.key.assign(key.begin(), key.end());
        keys_.push_back(std::move(known));
    }

    /// arm_malformed for the test relay.
    void arm_malformed() { malformed_once_ = true; }

    /// responses_seen for the test relay.
    int responses_seen() const { return responses_seen_; }

    /// handshakes for the test relay.
    int handshakes(tunnel::OverlayIp overlay) const {
        const auto found = find_session(overlay);
        if (!found.has_value())
            return 0;
        return sessions_[*found].handshakes;
    }

    /// pause_read for the test relay.
    void pause_read(tunnel::OverlayIp overlay, bool pause) {
        const auto session_at = find_session(overlay);
        if (!session_at.has_value() || !sessions_[*session_at].conn.has_value())
            return;
        conns_[*sessions_[*session_at].conn].pause_read = pause;
    }

    /// cut for the test relay.
    void cut(tunnel::OverlayIp overlay) {
        const auto session_at = find_session(overlay);
        if (!session_at.has_value() || !sessions_[*session_at].conn.has_value())
            return;
        drop_conn(*sessions_[*session_at].conn);
    }

    /// Closes every connection and refuses new ones, so a client cannot resume.
    void seal() {
        refuse_ = true;
        for (size_t index = 0; index < conns_.size(); ++index)
            drop_conn(index);
    }

    /// Accepts connections again after seal.
    void unseal() { refuse_ = false; }

    /// TCP connections accepted, including ones seal closed at once.
    int accepts() const { return accepts_; }

    /// send_go_away for the test relay.
    void send_go_away(tunnel::OverlayIp overlay) {
        const auto session_at = find_session(overlay);
        if (!session_at.has_value() || !sessions_[*session_at].conn.has_value())
            return;
        const auto body = tunnel::encode_go_away(tunnel::go_away_draining);
        append_record(*session_at, *sessions_[*session_at].conn, 0, body);
    }

    /// replay_last for the test relay.
    void replay_last(tunnel::OverlayIp overlay) {
        const auto session_at = find_session(overlay);
        if (!session_at.has_value() || sessions_[*session_at].last_forward.empty())
            return;
        if (!sessions_[*session_at].conn.has_value())
            return;
        append_bytes(*sessions_[*session_at].conn, sessions_[*session_at].last_forward);
    }

    /// Highest acknowledgement `overlay` has advertised for records sent to it.
    uint64_t client_ack(tunnel::OverlayIp overlay) const {
        const auto session_at = find_session(overlay);
        if (!session_at.has_value())
            return 0;
        return sessions_[*session_at].client_ack;
    }

    /// Data records this relay has written to `overlay`.
    int forwarded_to(tunnel::OverlayIp overlay) const {
        const auto session_at = find_session(overlay);
        if (!session_at.has_value())
            return 0;
        return sessions_[*session_at].forwarded;
    }

    /// Writes one datagram to `destination` with an explicit sequence.
    ///
    /// The relay's own sequence counter is left alone, so a test can deliver
    /// sequence 2 before sequence 1.
    bool inject(
        tunnel::OverlayIp destination,
        uint64_t sequence,
        tunnel::OverlayIp source,
        std::span<const uint8_t> payload
    ) {
        const auto session_at = find_session(destination);
        if (!session_at.has_value() || !sessions_[*session_at].conn.has_value())
            return false;
        tunnel::DataFrame data;
        data.source = source;
        data.destination = destination;
        data.protocol = tunnel::protocol_udp;
        data.source_port = 2300;
        data.destination_port = 2300;
        data.payload = payload;
        std::array<uint8_t, tunnel::max_record_bytes> encoded{};
        size_t encoded_len = 0;
        if (!tunnel::encode_data(data, encoded, encoded_len))
            return false;
        append_record(
            *session_at,
            *sessions_[*session_at].conn,
            sequence,
            std::span<const uint8_t>(encoded.data(), encoded_len)
        );
        return true;
    }

    /// pump for the test relay.
    void pump() {
        accept_new();
        for (size_t index = 0; index < conns_.size(); ++index) {
            if (!conns_[index].socket.open())
                continue;
            flush(index);
            if (!conns_[index].socket.open())
                continue;
            if (!conns_[index].pause_read)
                read_from(index);
            if (!conns_[index].socket.open())
                continue;
            if (!conns_[index].authed)
                authenticate(index);
            else
                process(index);
            if (index < conns_.size() && conns_[index].socket.open())
                flush(index);
        }
    }

  private:

    HeldSocket listener_{};
    uint16_t port_{};
    std::vector<KnownKey> keys_{};
    std::vector<Session> sessions_{};
    std::vector<Conn> conns_{};
    std::vector<HeldRecord> held_{};
    bool malformed_once_{};
    bool refuse_{};
    int accepts_{};
    int responses_seen_{};
    uint64_t nonce_counter_{1};

    /// find_session for the test relay.
    std::optional<size_t> find_session(tunnel::OverlayIp overlay) const {
        for (size_t index = 0; index < sessions_.size(); ++index) {
            if (sessions_[index].overlay == overlay)
                return index;
        }
        return std::nullopt;
    }

    /// find_key for the test relay.
    const KnownKey* find_key(tunnel::OverlayIp overlay, uint32_t key_id) const {
        for (const KnownKey& known : keys_) {
            if (known.overlay == overlay && known.key_id == key_id)
                return &known;
        }
        return nullptr;
    }

    /// drop_conn for the test relay.
    void drop_conn(size_t conn_index) {
        if (conn_index >= conns_.size())
            return;
        conns_[conn_index].socket.close();
        conns_[conn_index].authed = false;
        if (!conns_[conn_index].session.has_value())
            return;
        Session& session = sessions_[*conns_[conn_index].session];
        if (session.conn.has_value() && *session.conn == conn_index)
            session.conn.reset();
    }

    /// append_bytes for the test relay.
    void append_bytes(size_t conn_index, std::span<const uint8_t> bytes) {
        conns_[conn_index].outbound.insert(
            conns_[conn_index].outbound.end(), bytes.begin(), bytes.end()
        );
    }

    /// append_record for the test relay.
    void append_record(
        size_t session_at, size_t conn_index, uint64_t sequence, std::span<const uint8_t> record
    ) {
        tunnel::StreamRecord frame;
        frame.sequence = sequence;
        frame.acknowledge = sessions_[session_at].received;
        frame.record = record;
        std::array<uint8_t, tunnel::stream_header_bytes + tunnel::max_record_bytes> wire{};
        size_t written = 0;
        if (!tunnel::encode_stream(frame, wire, written))
            return;
        append_bytes(conn_index, std::span<const uint8_t>(wire.data(), written));
    }

    /// fill_nonce for the test relay.
    void fill_nonce(std::array<uint8_t, tunnel::auth_nonce_bytes>& nonce) {
        for (size_t index = 0; index < nonce.size(); ++index)
            nonce[index] = static_cast<uint8_t>(nonce_counter_ + index);
        ++nonce_counter_;
    }

    /// push_challenge for the test relay.
    void push_challenge(Conn& conn) {
        std::array<uint8_t, tunnel::stream_header_bytes + tunnel::auth_challenge_bytes> wire{};
        std::array<uint8_t, tunnel::auth_challenge_bytes> body{};
        tunnel::StreamRecord frame;
        frame.sequence = 0;
        frame.acknowledge = 0;
        if (malformed_once_) {
            malformed_once_ = false;
            body[0] = tunnel::version;
            body[1] = tunnel::auth_response_kind;
            frame.record = std::span<const uint8_t>(body.data(), 2);
        } else {
            fill_nonce(conn.nonce);
            tunnel::AuthChallenge challenge;
            challenge.nonce = conn.nonce;
            body = tunnel::encode_challenge(challenge);
            frame.record = body;
        }
        size_t written = 0;
        if (!tunnel::encode_stream(frame, wire, written))
            return;
        conn.outbound.insert(
            conn.outbound.end(), wire.begin(), wire.begin() + static_cast<std::ptrdiff_t>(written)
        );
    }

    /// accept_new for the test relay.
    void accept_new() {
        if (!listener_.open())
            return;
        for (int round = 0; round < 8; ++round) {
            const intptr_t fd = oa::netgame::sock::stream_accept(listener_.handle);
            if (fd == oa::netgame::sock::invalid_socket)
                return;
            ++accepts_;
            if (refuse_) {
                HeldSocket discard;
                discard.adopt(fd);
                continue;
            }
            Conn conn;
            conn.socket.adopt(fd);
            push_challenge(conn);
            conns_.push_back(std::move(conn));
        }
    }

    /// flush for the test relay.
    void flush(size_t conn_index) {
        Conn& conn = conns_[conn_index];
        for (int round = 0; round < io_rounds && conn.sent < conn.outbound.size(); ++round) {
            const std::ptrdiff_t wrote = oa::netgame::sock::stream_write(
                conn.socket.handle,
                conn.outbound.data() + conn.sent,
                conn.outbound.size() - conn.sent
            );
            if (wrote < 0) {
                drop_conn(conn_index);
                return;
            }
            if (wrote == 0)
                return;
            conn.sent += static_cast<size_t>(wrote);
        }
        if (conn.sent >= conn.outbound.size()) {
            conn.outbound.clear();
            conn.sent = 0;
        }
    }

    /// read_from for the test relay.
    void read_from(size_t conn_index) {
        Conn& conn = conns_[conn_index];
        for (int round = 0; round < io_rounds; ++round) {
            uint8_t buffer[4096];
            const std::ptrdiff_t got =
                oa::netgame::sock::stream_read(conn.socket.handle, buffer, sizeof buffer);
            if (got == 0)
                return;
            if (got < 0) {
                drop_conn(conn_index);
                return;
            }
            conn.inbound.insert(conn.inbound.end(), buffer, buffer + got);
        }
    }

    /// take_frame for the test relay.
    FrameRead take_frame(size_t conn_index, std::vector<uint8_t>& frame) {
        const auto total = tunnel::record_total_length(conns_[conn_index].inbound);
        if (!total.has_value() || conns_[conn_index].inbound.size() < *total)
            return FrameRead::need_more;
        if (*total > tunnel::stream_header_bytes + tunnel::max_record_bytes) {
            drop_conn(conn_index);
            return FrameRead::dropped;
        }
        const auto length = static_cast<std::ptrdiff_t>(*total);
        frame.assign(
            conns_[conn_index].inbound.begin(), conns_[conn_index].inbound.begin() + length
        );
        conns_[conn_index].inbound.erase(
            conns_[conn_index].inbound.begin(), conns_[conn_index].inbound.begin() + length
        );
        return FrameRead::ready;
    }

    /// write_to_session for the test relay.
    void write_to_session(size_t dest_session, std::span<const uint8_t> inner) {
        std::array<uint8_t, tunnel::stream_header_bytes + tunnel::max_record_bytes> wire{};
        size_t written = 0;
        if (!sessions_[dest_session].stream.enqueue(inner, wire, written))
            return;
        sessions_[dest_session].last_forward.assign(
            wire.begin(), wire.begin() + static_cast<std::ptrdiff_t>(written)
        );
        if (!sessions_[dest_session].conn.has_value())
            return;
        const size_t conn_index = *sessions_[dest_session].conn;
        if (!conns_[conn_index].socket.open())
            return;
        append_bytes(conn_index, std::span<const uint8_t>(wire.data(), written));
        ++sessions_[dest_session].forwarded;
    }

    /// forward for the test relay.
    void forward(size_t from_session, std::span<const uint8_t> inner) {
        tunnel::DataFrame data;
        if (tunnel::decode_data(inner, data) != tunnel::DecodeFault::none)
            return;
        if (!(data.source == sessions_[from_session].overlay))
            return;
        const auto dest = find_session(data.destination);
        if (!dest.has_value()) {
            // The destination may not have attached yet. Hold the frame and
            // deliver it when that overlay's session appears. The sender was
            // already acknowledged: the bytes live here, not in its resend ring.
            HeldRecord held;
            held.destination = data.destination;
            held.record.assign(inner.begin(), inner.end());
            held_.push_back(std::move(held));
            return;
        }
        write_to_session(*dest, inner);
    }

    /// release_held for the test relay.
    void release_held(tunnel::OverlayIp overlay) {
        std::vector<HeldRecord> kept;
        kept.reserve(held_.size());
        for (HeldRecord& held : held_) {
            if (!(held.destination == overlay)) {
                kept.push_back(std::move(held));
                continue;
            }
            const auto dest = find_session(overlay);
            if (!dest.has_value()) {
                kept.push_back(std::move(held));
                continue;
            }
            write_to_session(*dest, held.record);
        }
        held_ = std::move(kept);
    }

    /// accept_server for the test relay.
    ServerRecv accept_server(
        Session& session, std::span<const uint8_t> frame, std::span<uint8_t> body, size_t& body_len
    ) {
        body_len = 0;
        tunnel::StreamRecord record;
        if (tunnel::decode_stream(frame, record) != tunnel::DecodeFault::none)
            return ServerRecv::bad;
        session.stream.observe_acknowledge(record.acknowledge);
        if (record.acknowledge > session.client_ack)
            session.client_ack = record.acknowledge;
        if (record.sequence == 0 || record.sequence <= session.received)
            return ServerRecv::duplicate;
        if (record.record.size() > body.size())
            return ServerRecv::bad;
        std::copy(record.record.begin(), record.record.end(), body.begin());
        body_len = record.record.size();
        session.received = record.sequence;
        return ServerRecv::deliver;
    }

    /// process for the test relay.
    void process(size_t conn_index) {
        if (!conns_[conn_index].session.has_value())
            return;
        const size_t session_at = *conns_[conn_index].session;
        while (conns_[conn_index].socket.open()) {
            std::vector<uint8_t> frame;
            const FrameRead read = take_frame(conn_index, frame);
            if (read != FrameRead::ready)
                return;
            std::array<uint8_t, tunnel::max_record_bytes> body{};
            size_t body_len = 0;
            Session& session = sessions_[session_at];
            const uint64_t before = session.received;
            const ServerRecv result = accept_server(session, frame, body, body_len);
            if (result == ServerRecv::bad) {
                drop_conn(conn_index);
                return;
            }
            if (session.received != before)
                append_record(session_at, conn_index, 0, {});
            if (result == ServerRecv::deliver)
                forward(session_at, std::span<const uint8_t>(body.data(), body_len));
        }
    }

    /// authenticate for the test relay.
    void authenticate(size_t conn_index) {
        std::vector<uint8_t> frame;
        const FrameRead read = take_frame(conn_index, frame);
        if (read != FrameRead::ready)
            return;
        tunnel::StreamRecord record;
        if (tunnel::decode_stream(frame, record) != tunnel::DecodeFault::none) {
            drop_conn(conn_index);
            return;
        }
        tunnel::AuthResponse response;
        if (tunnel::decode_response(record.record, response) != tunnel::DecodeFault::none) {
            drop_conn(conn_index);
            return;
        }
        ++responses_seen_;
        const KnownKey* known = find_key(response.overlay, response.key_id);
        const auto want = known == nullptr
                              ? oa::base::sha256::Digest{}
                              : tunnel::hmac_sha256_two(
                                    known->key, tunnel::auth_context, conns_[conn_index].nonce
                                );
        if (known == nullptr || !tunnel::same_hmac(want, response.hmac)) {
            drop_conn(conn_index);
            return;
        }
        const uint64_t client_ack = record.acknowledge;
        const auto existing = find_session(response.overlay);
        size_t session_at = 0;
        bool resumed = false;
        if (!existing.has_value()) {
            Session created;
            created.overlay = response.overlay;
            created.key_id = response.key_id;
            created.stream.seed_outbound(client_ack);
            sessions_.push_back(std::move(created));
            session_at = sessions_.size() - 1;
        } else if (sessions_[*existing].key_id == response.key_id) {
            session_at = *existing;
            resumed = true;
        } else {
            session_at = *existing;
            sessions_[session_at].stream = tunnel::Stream{};
            sessions_[session_at].received = 0;
            sessions_[session_at].key_id = response.key_id;
            sessions_[session_at].stream.seed_outbound(client_ack);
        }
        if (sessions_[session_at].conn.has_value() && *sessions_[session_at].conn != conn_index)
            drop_conn(*sessions_[session_at].conn);
        sessions_[session_at].conn = conn_index;
        ++sessions_[session_at].handshakes;
        conns_[conn_index].authed = true;
        conns_[conn_index].session = session_at;
        if (resumed) {
            // The acknowledgement in the response is where the client asked
            // the replay to start. Records at or below it are not sent again.
            sessions_[session_at].stream.observe_acknowledge(client_ack);
            if (client_ack > sessions_[session_at].client_ack)
                sessions_[session_at].client_ack = client_ack;
            append_record(session_at, conn_index, 0, {});
            std::array<uint64_t, tunnel::resend_capacity> sequences{};
            size_t count = 0;
            sessions_[session_at].stream.unacknowledged_sequences(sequences, count);
            std::array<uint8_t, tunnel::stream_header_bytes + tunnel::max_record_bytes> wire{};
            for (size_t index = 0; index < count; ++index) {
                size_t written = 0;
                if (!sessions_[session_at].stream.take_resend(sequences[index], wire, written))
                    continue;
                append_bytes(conn_index, std::span<const uint8_t>(wire.data(), written));
            }
        }
        process(conn_index);
        release_held(response.overlay);
    }
};

} // namespace oa::boneyards::tunnel::test
