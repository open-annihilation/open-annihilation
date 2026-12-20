// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Reads a captured Kingdoms game. Each sealed datagram is opened with the
// Kingdoms condenser, split with the Kingdoms record sizes, and sent again.

#include "oa/kingdoms/session/recording.hpp"

#include "oa/kingdoms/session/recording/game_file.hpp"
#include "oa/kingdoms/session/recording/recording_walk.hpp"

#include "oa/kingdoms/netgame/records.hpp"
#include "oa/kingdoms/netgame/transport/condenser.hpp"
#include "oa/kingdoms/netgame/transport/receive.hpp"
#include "oa/netgame/match_records/shaped.hpp"
#include "oa/netgame/transport/dplay/engine.hpp"
#include "oa/netgame/transport/frame.hpp"
#include "oa/netgame/transport/presence.hpp"
#include "oa/netgame/transport/session.hpp"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <iterator>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace oa::kingdoms::session::recording {
namespace {

namespace net = oa::netgame;
namespace dplay = oa::netgame::dplay;
namespace shared = oa::netgame::match_records;
namespace transport = oa::kingdoms::netgame::transport;

constexpr char kUnreadable[] = "The recording could not be read.";
constexpr char kIncomplete[] = "The recording is incomplete.";
constexpr char kClosed[] = "The recording has a message that does not open.";
constexpr char kUnknown[] = "The recording has a record this game does not accept.";
constexpr char kTail[] = "The recording has bytes after its last record.";
constexpr char kDatagram[] = "The recording does not send back to the same bytes.";
constexpr char kRecord[] = "A record does not write back to the same bytes.";
constexpr int kSenders = 16;
constexpr int kRosterSeats = 10;
constexpr uint8_t kUnitState = 0x2c;
constexpr uint8_t kRoster = 0x1c;
/// The most a recorded game may hold: many hours of the largest battles.
constexpr std::size_t kGameFileLimit = std::size_t{512} << 20;

struct Walk {
    Read* read{};
    Frames* frames{};
    bool (*on_record)(void*, const Record&){};
    void* hook{};
    bool stop{};
    bool saw_tick{};
    uint32_t last_tick{};
    uint32_t sender_id[kSenders]{};
    uint32_t sender_tick[kSenders]{};
    int sender_n{};
    uint32_t seat_id[kRosterSeats]{};
    int seat_index[kRosterSeats]{};
    int seat_n{};
};

struct Sent {
    std::vector<uint8_t> bytes;
};

bool same(std::span<const uint8_t> left, std::span<const uint8_t> right) {
    return left.size() == right.size() && std::equal(left.begin(), left.end(), right.begin());
}

/// True when the datagrams differ only in the unused literal after the end marker.
bool clear_tail_difference(std::span<const uint8_t> sent, std::span<const uint8_t> captured) {
    constexpr auto tail = net::condenser_clear_tail_bytes;
    if (sent.size() != captured.size() || sent.size() < tail)
        return false;
    const auto last = sent.size() - 1;
    for (std::size_t i = 0; i < last; ++i) {
        if (sent[i] != captured[i])
            return false;
    }
    return sent[last] == 0 && captured[last] != 0 && sent[last - 1] == 0 && sent[last - 2] == 0;
}

uint32_t
capture_send(void* context, uint32_t, uint32_t, uint32_t, const uint8_t* data, uint32_t size) {
    auto& sent = *static_cast<Sent*>(context);
    sent.bytes.assign(data, data + size);
    return net::transport_result::ok;
}

void fail(Read& read, const char* problem) {
    if (read.problem.empty())
        read.problem = problem;
}

int seat_of(const Walk& walk, uint32_t id) {
    for (int i = 0; i < walk.seat_n; ++i) {
        if (walk.seat_id[i] == id)
            return walk.seat_index[i];
    }
    return -1;
}

uint32_t remembered_tick(const Walk& walk, uint32_t sender) {
    for (int i = 0; i < walk.sender_n; ++i) {
        if (walk.sender_id[i] == sender)
            return walk.sender_tick[i];
    }
    return 0;
}

void remember_tick(Walk& walk, uint32_t sender, uint32_t tick) {
    for (int i = 0; i < walk.sender_n; ++i) {
        if (walk.sender_id[i] == sender) {
            walk.sender_tick[i] = tick;
            return;
        }
    }
    if (walk.sender_n >= kSenders)
        return;
    walk.sender_id[walk.sender_n] = sender;
    walk.sender_tick[walk.sender_n] = tick;
    ++walk.sender_n;
}

void note_roster(Walk& walk, std::span<const uint8_t> record) {
    if (record.size() != 51 || record[0] != kRoster)
        return;
    walk.seat_n = 0;
    for (int seat = 0; seat < kRosterSeats; ++seat) {
        const auto id = net::load_u32(record.data() + 1 + static_cast<std::size_t>(seat) * 5);
        if (id == 0)
            continue;
        walk.seat_id[walk.seat_n] = id;
        walk.seat_index[walk.seat_n] = seat;
        ++walk.seat_n;
    }
}

template <class Body>
bool rewrite_body(std::span<const uint8_t> record) {
    if (record.empty() || record[0] != Body::type || record.size() > 0xffffu)
        return false;
    const auto length = static_cast<uint16_t>(record.size());
    Body body{};
    const auto visit = [](auto& visitor, auto& fields) { shared::visit_fields(visitor, fields); };
    if (shared::decode_shaped(record.data(), record.size(), Body::type, length, &body, visit) !=
        net::WireError::ok)
        return false;
    std::vector<uint8_t> out(record.size());
    std::size_t written = 0;
    if (shared::encode_shaped(body, Body::type, length, out.data(), out.size(), &written, visit) !=
        net::WireError::ok)
        return false;
    return written == record.size() && std::memcmp(out.data(), record.data(), record.size()) == 0;
}

bool field_rewrite(std::span<const uint8_t> record) {
    switch (record[0]) {
    case 0x0c:
        return rewrite_body<shared::FeatureEvent<0x0c>>(record);
    case 0x0e:
        return rewrite_body<shared::CobStart<0x0e>>(record);
    case 0x12:
        return rewrite_body<shared::BuilderLink<0x12>>(record);
    case 0x16:
        return rewrite_body<shared::PlayerValueRequest<0x16>>(record);
    case 0x17:
        return rewrite_body<shared::PlayerValueReply<0x17>>(record);
    case 0x19:
        return rewrite_body<shared::Reject<0x19>>(record);
    case 0x1a:
        return rewrite_body<shared::DisconnectNotice<0x1a>>(record);
    case 0x1f:
        return rewrite_body<shared::MachineGroupRequest<0x1f>>(record);
    default:
        return false;
    }
}

void note_record(Walk& walk, std::span<const uint8_t> record, uint32_t sequence) {
    auto& read = *walk.read;
    if (record.empty()) {
        ++read.tails;
        fail(read, kTail);
        return;
    }
    const auto type = record[0];
    if (type >= type_slots) {
        ++read.unknown;
        fail(read, kUnknown);
        return;
    }
    ++read.records;
    ++read.by_type[type];
    note_roster(walk, record);
    Record yielded;
    yielded.delta = walk.frames->delta;
    yielded.time_sec = walk.frames->time_sec;
    yielded.time_usec = walk.frames->time_usec;
    yielded.direction = walk.frames->direction;
    yielded.sender = walk.frames->sender;
    yielded.target = walk.frames->target;
    yielded.seat = seat_of(walk, walk.frames->sender);
    yielded.sequence = sequence;
    yielded.bytes = record;
    yielded.frame_at = walk.frames->frame_at;
    yielded.frame_size = walk.frames->frame_size;
    if (type == kUnitState && record.size() >= 7) {
        yielded.tick = net::load_u32(record.data() + 3);
        yielded.states_tick = true;
        remember_tick(walk, yielded.sender, yielded.tick);
        if (!walk.saw_tick || yielded.tick > walk.last_tick)
            walk.last_tick = yielded.tick;
        walk.saw_tick = true;
    } else {
        yielded.tick = remembered_tick(walk, yielded.sender);
    }
    if (owed_reason(type) == nullptr) {
        if (field_rewrite(record)) {
            ++read.rewritten;
            ++read.rewritten_type[type];
        } else {
            ++read.mismatches;
            fail(read, kRecord);
        }
    } else {
        ++read.owed;
        ++read.owed_type[type];
    }
    if (walk.on_record != nullptr && !walk.stop && !walk.on_record(walk.hook, yielded))
        walk.stop = true;
}

bool take_datagram(Walk& walk, std::span<const uint8_t> sealed) {
    if (walk.stop)
        return true;
    auto& read = *walk.read;
    std::vector<uint8_t> clear;
    if (!walk.frames->open(sealed, clear)) {
        ++read.open_failures;
        fail(read, kClosed);
        return false;
    }
    std::vector<uint8_t> sent;
    if (!walk.frames->send_again(sealed, clear, sent)) {
        ++read.datagram_failures;
        fail(read, kDatagram);
        return false;
    }
    ++read.datagrams;
    if (sealed[0] == net::condenser_type_stored) {
        ++read.stored;
        if (!same(sent, sealed)) {
            ++read.datagram_failures;
            fail(read, kDatagram);
            return false;
        }
    } else {
        ++read.compressed;
        if (same(sent, sealed))
            ++read.identical;
        else if (clear_tail_difference(sent, sealed))
            ++read.clear_tails;
        else {
            ++read.datagram_failures;
            fail(read, kDatagram);
            return false;
        }
    }
    if (clear.size() < net::frame_header_bytes) {
        ++read.tails;
        fail(read, kTail);
        return false;
    }
    // Two Open Annihilation machines compare their mods in a frame of its own.
    // It is no record of the game.
    if (clear.size() > net::frame_header_bytes &&
        clear[net::frame_header_bytes] == net::presence_record_type)
        return true;
    const auto sequence = net::load_u32(clear.data());
    auto ring = std::make_unique<net::PeerRecords>();
    net::UnpackOutcome outcome{};
    const auto error = transport::net_unpack_received_frame(
        *ring, clear, 0, walk.frames->sender, walk.frames->target, false, outcome
    );
    if (error != net::WireError::ok || outcome != net::UnpackOutcome::unpacked) {
        if (error == net::WireError::invalid_type || error == net::WireError::zero_length_record)
            ++read.unknown;
        else
            ++read.tails;
        fail(read, error == net::WireError::invalid_type ? kUnknown : kTail);
        return false;
    }
    std::vector<uint8_t> rebuilt(clear.begin(), clear.begin() + net::frame_header_bytes);
    const uint8_t* data = nullptr;
    uint16_t length = 0;
    while (net::pop_due_record(ring.get(), 0, &data, &length)) {
        if (data == nullptr || length == 0) {
            ++read.tails;
            fail(read, kTail);
            return false;
        }
        const std::span<const uint8_t> record{data, length};
        note_record(walk, record, sequence);
        rebuilt.insert(rebuilt.end(), record.begin(), record.end());
        if (walk.stop)
            return true;
    }
    if (!same(rebuilt, clear)) {
        ++read.tails;
        fail(read, kTail);
        return false;
    }
    return read.problem.empty();
}

bool deliver_sealed(void* hook, std::span<const uint8_t> sealed) {
    return take_datagram(*static_cast<Walk*>(hook), sealed);
}

/// Keeps the name a join message or the host's player list gives a player.
/// The machine's own system player has no name to show.
void note_player(Read& read, const net::dplay::PlayerInfo& player) {
    if (player.flags & net::dplay::player_flag::system_player)
        return;
    const std::string_view name = player.has_long_name ? player.long_name : player.short_name;
    if (!name.empty())
        read.named.push_back({player.id, std::string(name)});
}

void take_session_message(void* hook, std::span<const uint8_t> bytes) {
    auto& walk = *static_cast<Walk*>(hook);
    const auto message = std::make_unique<net::dplay::Message>();
    if (net::dplay::decode_message(bytes.data(), bytes.size(), message.get()) !=
        net::dplay::ParseError::ok)
        return;
    if (message->command == net::dplay::command::create_player)
        note_player(*walk.read, message->player);
    else if (message->command == net::dplay::command::super_enum_players_reply)
        for (const auto& player : std::span(message->roster).first(message->roster_count))
            note_player(*walk.read, player);
}

/// Notes the player a player chunk names. A player without a name has none to show.
void name_player(Read& read, std::span<const uint8_t> payload) {
    if (payload.size() <= sizeof(uint32_t))
        return;
    const auto name = payload.subspan(sizeof(uint32_t));
    read.named.push_back(
        {net::load_u32(payload.data()),
         std::string(reinterpret_cast<const char*>(name.data()), name.size())}
    );
}

/// Reads a recorded game's chunks in order. The last chunk may be cut short: a
/// game that ended in a crash plays as far as its file goes.
void walk_game(Walk& walk, std::span<const uint8_t> view) {
    auto& read = *walk.read;
    auto& frames = *walk.frames;
    game_file::Header header;
    std::size_t at = 0;
    if (const auto* problem = game_file::take_header(view, header, at)) {
        read.problem = problem;
        return;
    }
    read.map = header.map;
    read.game = header.game;
    read.player = header.player;
    read.mod = header.mod;
    frames.base = view.data();
    const auto layout = oa::kingdoms::netgame::records::kingdoms_record_layout();
    CaptureCounts counts;
    const auto ignore = [](std::span<const uint8_t>) { return true; };
    game_file::Chunk chunk;
    uint32_t before = 0;
    auto next = game_file::next_chunk(view, at, chunk);
    for (; next == game_file::Next::chunk && !walk.stop;
         next = game_file::next_chunk(view, at, chunk)) {
        using enum game_file::ChunkKind;
        frames.delta = chunk.ms - before;
        before = chunk.ms;
        const auto payload = chunk.payload;
        const bool relayed_payload = chunk.kind == relayed;
        if (chunk.kind == sent || chunk.kind == received || relayed_payload) {
            frames.direction = relayed_payload ? chunk.direction : chunk.kind == received;
            read.relayed = read.relayed || relayed_payload;
            const auto framing = relayed_payload ? CaptureFraming::relay : CaptureFraming::datagram;
            if (!split_capture_payload(payload, &layout, counts, framing, ignore, frames)) {
                fail(read, kIncomplete);
                return;
            }
        } else if (chunk.kind == player) {
            name_player(read, payload);
        } else if (chunk.kind == left && payload.size() >= sizeof(uint32_t)) {
            read.left.push_back({net::load_u32(payload.data()), chunk.tick});
        } else if (chunk.kind == end)
            return;
    }
    if (next == game_file::Next::bad)
        fail(read, kIncomplete);
}

void finish(Walk& walk) {
    auto& read = *walk.read;
    if (!read.problem.empty())
        return;
    if (walk.saw_tick)
        read.length = std::to_string(walk.last_tick) + " ticks";
    else if (read.records == 1)
        read.length = "1 record";
    else if (read.records > 1)
        read.length = std::to_string(read.records) + " records";
}

} // namespace

namespace net = oa::netgame;
namespace dplay = oa::netgame::dplay;
namespace transport = oa::kingdoms::netgame::transport;

struct Frames::Pipe {
    std::unique_ptr<dplay::Engine> engine = std::make_unique<dplay::Engine>();
    net::session::Session session{};
    net::Condenser condenser{};
    net::TrafficStats stats{};
    std::vector<uint8_t> buffer;

    Pipe() {
        session.initialized = true;
        session.backend.engine = engine.get();
    }
};

const char* owed_reason(uint8_t type) noexcept {
    switch (type) {
    case 0x0c:
    case 0x0e:
    case 0x12:
    case 0x16:
    case 0x17:
    case 0x19:
    case 0x1a:
    case 0x1f:
        return nullptr;
    case 0x02:
        return "the clock message is built from the tick and the clock, which the reader does not "
               "keep";
    case 0x05:
        return "no writer emits the captured chat text";
    case 0x06:
        return "the spawn writer uses flags the reader does not store";
    case 0x14:
        return "the loaded-roster writer does not read the ack the reader stores";
    case 0x1c:
        return "the roster writer builds seats and start marks, not the stored flag bytes";
    case 0x1d:
        return "the reader stores the ack and drops the id, and nothing emits that ack";
    case 0x1e:
        return "the setup writer emits a machine-group exchange, not this captured body";
    case 0x20:
        return "the group reply is built from a request the reader does not keep";
    case 0x24:
        return "the status writer fills positions from the seat and a request, not the stored "
               "positions";
    case 0x26:
        return "the load writer uses progress and ready hooks, not the stored load state";
    case 0x2c:
        return "a unit-state delta has no coordinate width, and a plain body does not write the "
               "captured speed and build bytes";
    case 0x2d:
        return "the name writer sends the next local batch, and the reader only appends names";
    default:
        break;
    }
    if (type >= 0x02 && type <= 0x2e)
        return "the records module has no writer that emits this record";
    return "the type is not a game record";
}

Frames::Frames() : pipe_(std::make_unique<Pipe>()) {
}

Frames::~Frames() = default;

bool Frames::open(std::span<const uint8_t> sealed, std::vector<uint8_t>& clear) {
    if (sealed.size() > dplay::receive_queue_bytes)
        return false;
    auto& engine = *pipe_->engine;
    engine.queue_head = 0;
    engine.queue_count = 1;
    engine.bytes_start = 0;
    engine.bytes_end = static_cast<uint32_t>(sealed.size());
    engine.queue[0] = {1, 19, 0, static_cast<uint32_t>(sealed.size())};
    std::copy(sealed.begin(), sealed.end(), engine.queue_bytes);
    net::condenser_init(&pipe_->condenser);
    pipe_->buffer.resize(std::max(sealed.size(), net::condenser_decoded_bytes));
    uint32_t size = static_cast<uint32_t>(pipe_->buffer.size());
    auto status = transport::net_decode_condenser_frame(
        pipe_->condenser, pipe_->session, pipe_->stats, pipe_->buffer.data(), size
    );
    if (status == net::transport_result::buffer_too_small && size > pipe_->buffer.size() &&
        size <= (1u << 20)) {
        pipe_->buffer.resize(size);
        size = static_cast<uint32_t>(pipe_->buffer.size());
        status = transport::net_decode_condenser_frame(
            pipe_->condenser, pipe_->session, pipe_->stats, pipe_->buffer.data(), size
        );
    }
    if (status != net::transport_result::ok || size == 0 || size > pipe_->buffer.size())
        return false;
    clear.assign(pipe_->buffer.begin(), pipe_->buffer.begin() + size);
    return true;
}

bool Frames::send_again(
    std::span<const uint8_t> sealed, std::span<const uint8_t> clear, std::vector<uint8_t>& sent
) {
    if (clear.size() + net::condenser_header_bytes > net::condenser_stage_bytes)
        return false;
    Sent holder;
    const net::NetTransport wire{&holder, capture_send, nullptr};
    net::condenser_init(&pipe_->condenser);
    pipe_->stats = {};
    const bool stored = sealed[0] == net::condenser_type_stored;
    if (!transport::net_log_send_size(
            pipe_->condenser, wire, pipe_->stats, 1, 19, clear, stored ? 1u : 0u, true, false, 0
        ))
        return false;
    sent = std::move(holder.bytes);
    return true;
}

Read walk_recording(
    const std::filesystem::path& path, void* hook, bool (*on_record)(void*, const Record&)
) {
    Read read;
    std::ifstream in(path, std::ios::binary);
    std::error_code error;
    if (!in || std::filesystem::file_size(path, error) > kGameFileLimit) {
        read.problem = kUnreadable;
        return read;
    }
    std::vector<uint8_t> bytes(std::istreambuf_iterator<char>(in), {});
    const bool own = game_file::recognised(bytes);
    if (!own && bytes.size() > kRecordingExpandLimit) {
        read.problem = kUnreadable;
        return read;
    }
    std::vector<uint8_t> opened;
    std::span<const uint8_t> view = bytes;
    if (zstd_frame(bytes)) {
        if (!inflate_recording(bytes, opened)) {
            read.kind = Kind::relay;
            read.problem = kUnreadable;
            return read;
        }
        view = opened;
    }
    Frames frames;
    Walk walk;
    walk.read = &read;
    walk.frames = &frames;
    walk.on_record = on_record;
    walk.hook = hook;
    frames.deliver = deliver_sealed;
    frames.hook = &walk;
    frames.session_message = take_session_message;
    const auto layout = oa::kingdoms::netgame::records::kingdoms_record_layout();
    CaptureCounts counts;
    const auto ignore = [](std::span<const uint8_t>) { return true; };
    if (own) {
        read.kind = Kind::game;
        walk_game(walk, view);
    } else if (view.size() >= 4 && std::memcmp(view.data(), "CGR1", 4) == 0) {
        read.kind = Kind::relay;
        read.sent_only = true;
        read.relayed = true;
        std::vector<Cgr1Record> payloads;
        Cgr1Header header;
        if (!parse_cgr1(view, payloads, &header)) {
            read.problem = kIncomplete;
            return read;
        }
        read.player = header.player;
        read.game = header.game;
        frames.base = view.data();
        for (const auto& payload : payloads) {
            if (walk.stop)
                break;
            frames.delta = payload.delta;
            frames.direction = payload.direction;
            frames.time_sec = 0;
            frames.time_usec = 0;
            if (!split_capture_payload(
                    payload.payload, &layout, counts, CaptureFraming::relay, ignore, frames
                )) {
                if (read.problem.empty())
                    read.problem = kIncomplete;
                break;
            }
        }
    } else if (view.size() >= 4 && net::load_u32(view.data()) == kPcapMagic) {
        read.kind = Kind::capture;
        if (!read_pcap_records(view, &layout, counts, ignore, frames) && read.problem.empty())
            read.problem = kIncomplete;
    }
    finish(walk);
    return read;
}

Read read_file(const std::filesystem::path& path) {
    return walk_recording(path, nullptr, nullptr);
}

bool summarise_game(const std::filesystem::path& path, Summary& summary) {
    // The header and the players come first; the end chunk comes last.
    constexpr std::size_t front_bytes = std::size_t{64} << 10;
    std::ifstream in(path, std::ios::binary | std::ios::ate);
    if (!in)
        return false;
    const auto size = static_cast<std::size_t>(in.tellg());
    std::vector<uint8_t> front(std::min(size, front_bytes));
    in.seekg(0);
    in.read(reinterpret_cast<char*>(front.data()), static_cast<std::streamsize>(front.size()));
    if (!in || !game_file::recognised(front))
        return false;
    game_file::Header header;
    std::size_t at = 0;
    if (const auto* problem = game_file::take_header(front, header, at)) {
        summary.refusal = problem;
        return true;
    }
    Read read;
    read.kind = Kind::game;
    read.player = header.player;
    game_file::Chunk chunk;
    while (game_file::next_chunk(front, at, chunk) == game_file::Next::chunk) {
        summary.relayed = summary.relayed || chunk.kind == game_file::ChunkKind::relayed;
        if (chunk.kind == game_file::ChunkKind::player)
            name_player(read, chunk.payload);
    }
    // The header alone is longer than the end chunk.
    std::vector<uint8_t> last(game_file::chunk_header_bytes);
    in.seekg(static_cast<std::streamoff>(size - last.size()));
    in.read(reinterpret_cast<char*>(last.data()), static_cast<std::streamsize>(last.size()));
    std::size_t end_at = 0;
    if (in && game_file::next_chunk(last, end_at, chunk) == game_file::Next::chunk &&
        chunk.kind == game_file::ChunkKind::end)
        read.length = std::to_string(chunk.tick) + " ticks";
    describe_recording(read, summary.players, summary.length, summary.refusal);
    summary.map = header.map;
    summary.game = header.game;
    summary.player = header.player;
    return true;
}

} // namespace oa::kingdoms::session::recording
