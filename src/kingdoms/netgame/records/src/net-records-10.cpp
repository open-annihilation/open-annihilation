// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/netgame/records/transfer_records.hpp"
#include "oa/kingdoms/netgame/records.hpp"

#include "oa/base/bytes.hpp"
#include "oa/netgame/match_records/seats.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <new>
#include <ranges>
#include <utility>

namespace oa::kingdoms::netgame::records {
namespace {
constexpr auto received = static_cast<std::size_t>(oa::netgame::TrafficChannel::received);
constexpr auto sent = static_cast<std::size_t>(oa::netgame::TrafficChannel::sent);
} // namespace

void net_format_packet_rate_line(
    oa::netgame::TrafficStats& traffic,
    PacketRateCounts& counts,
    const media::video::DisplayTables& display,
    const media::video::ClockHooks& clock,
    std::span<char> line
) {
    constexpr uint32_t ticks_per_second = 30;
    constexpr uint32_t percent = 100;
    const uint32_t now = media::video::video_scale_display_clock(display, clock);
    auto& rates = traffic.debug;
    const uint32_t elapsed = now - rates.sample_time;
    if (elapsed >= ticks_per_second) {
        rates.sample_time = now;
        const auto rate = [elapsed](uint32_t change) {
            return change * ticks_per_second / elapsed;
        };
        const uint32_t sent_bytes = traffic.channel_bytes[sent] - rates.sampled_record_bytes[sent];
        rates.record_rate[received] =
            rate(traffic.channel_bytes[received] - rates.sampled_record_bytes[received]);
        rates.record_rate[sent] = rate(sent_bytes);
        const uint32_t packets = traffic.channel_records[received] - counts.sampled_received;
        counts.received_rate = rate(packets);
        if (counts.received_rate == 0 && static_cast<int32_t>(packets) > 0)
            counts.received_rate = 1;
        counts.sent_rate = counts.received_rate;
        rates.sampled_record_bytes[sent] = traffic.channel_bytes[sent];
        rates.sampled_record_bytes[received] = traffic.channel_bytes[received];
        counts.sampled_received = traffic.channel_records[received];
        counts.sampled_sent = traffic.channel_records[sent];

        if (static_cast<int32_t>(sent_bytes) > 0) {
            const uint32_t saved =
                rates.sampled_condensed_bytes - traffic.condensed_bytes + sent_bytes;
            rates.condensed_percent =
                static_cast<int32_t>(saved * percent) / static_cast<int32_t>(sent_bytes);
        } else {
            rates.condensed_percent = 0;
        }
        rates.sampled_condensed_bytes = traffic.condensed_bytes;
        rates.sent_rate = rate(traffic.sent_bytes - rates.sampled_sent_bytes);
        rates.sampled_sent_bytes = traffic.sent_bytes;
        rates.received_rate = rate(traffic.received_bytes - rates.sampled_received_bytes);
        rates.sampled_received_bytes = traffic.received_bytes;
        rates.sent_datagram_rate = rate(traffic.sent_datagrams - rates.sampled_sent_datagrams);
        rates.sampled_sent_datagrams = traffic.sent_datagrams;
        rates.received_datagram_rate =
            rate(traffic.received_datagrams - rates.sampled_received_datagrams);
        rates.sampled_received_datagrams = traffic.received_datagrams;
    }
    std::snprintf(
        line.data(),
        line.size(),
        "pS=%4d/%5d pR=%4d/%5d (S=%3d/%5d, R=%3d/%5d) C=%3d%%",
        static_cast<int32_t>(counts.sent_rate),
        static_cast<int32_t>(rates.record_rate[sent]),
        static_cast<int32_t>(counts.received_rate),
        static_cast<int32_t>(rates.record_rate[received]),
        static_cast<int32_t>(rates.sent_datagram_rate),
        static_cast<int32_t>(rates.sent_rate),
        static_cast<int32_t>(rates.received_datagram_rate),
        static_cast<int32_t>(rates.received_rate),
        rates.condensed_percent
    );
}

void net_sum_record_traffic(const oa::netgame::TrafficStats& traffic) noexcept {
    [[maybe_unused]] uint32_t received_records = 0;
    [[maybe_unused]] uint32_t sent_records = 0;
    [[maybe_unused]] uint32_t received_bytes = 0;
    [[maybe_unused]] uint32_t sent_bytes = 0;
    // Both tables reserve row zero. Visit only the record types in the remaining rows.
    const auto types = std::views::iota(std::size_t{1}, std::size(traffic.record_count));
    for (const auto type : types) {
        received_records += traffic.record_count[type][received];
        sent_records += traffic.record_count[type][sent];
        received_bytes += traffic.record_bytes[type][received];
        sent_bytes += traffic.record_bytes[type][sent];
    }
}

namespace {
namespace seat_lookup = oa::netgame::match_records;

constexpr uint8_t human_status = 1;
constexpr uint8_t computer_status = 2;
constexpr uint8_t mirrored_status = 3;
constexpr seat_lookup::SeatRules transfer_seat_rules{
    0, human_status, computer_status, 4, UINT32_MAX
};

/// Supplies the seat fields used by match lookups.
struct TransferSeatAccess {
    /// Returns the full network id.
    static uint32_t id(const KingdomsPlayer& seat) { return seat.directplay_id; }

    /// Returns the seat's role in the match.
    static uint8_t status(const KingdomsPlayer& seat) { return seat.status; }

    /// Tests the whole occupancy word.
    static uint32_t in_use(const KingdomsPlayer& seat) { return seat.occupied; }
};

/// Leaves out the extra seat reserved for a missing player.
std::span<const KingdomsPlayer> transfer_seats(const KingdomsGame& game) {
    return {game.players, OA_KINGDOMS_PLAYER_COUNT};
}

/// Finds the selected player's id, with no id for the spare seat.
uint32_t transfer_seat_id(const KingdomsGame& game, uint8_t slot) {
    return seat_lookup::seat_id<KingdomsPlayer, TransferSeatAccess>(
        transfer_seats(game), slot, transfer_seat_rules
    );
}

/// Resolves a console index, including the full integer used on a repeated lookup.
KingdomsPlayer* command_seat(KingdomsGame& game, uint32_t slot) {
    return slot < OA_KINGDOMS_PLAYER_COUNT ? &game.players[slot] : nullptr;
}

/// Accepts live local, computer and remote seats that have a player index.
bool live_command_seat(const KingdomsPlayer* seat) {
    return seat && seat->occupied &&
           (seat->status == human_status || seat->status == computer_status ||
            seat->status == mirrored_status) &&
           seat->index != OA_KINGDOMS_PLAYER_COUNT;
}

/// Reads the full integer value of one token, using the supplied default for a missing token.
int32_t seat_token(
    const sim::core::commands::ConsoleCommand& command,
    const sim::core::commands::ConsoleHooks& console,
    int32_t index,
    int32_t fallback
) {
    if (!console.token_int)
        not_implemented("console_get_token_int");
    return console.token_int(console.context, command, index, fallback);
}
} // namespace

void net_toggle_seat_status(
    Session& session,
    const sim::core::commands::ConsoleCommand& command,
    const sim::core::commands::ConsoleHooks& console
) {
    auto& game = session.game;
    const auto slot = static_cast<uint8_t>(seat_token(command, console, 1, game.local_seat));
    auto* seat = command_seat(game, slot);
    if (!live_command_seat(seat))
        return;
    if (!session.hooks.set_status)
        not_implemented("set_status");
    session.hooks.set_status(
        session.hooks.context, *seat, seat->status == human_status ? computer_status : human_status
    );
}

void net_set_slot_logo(
    Session& session,
    const sim::core::commands::ConsoleCommand& command,
    const sim::core::commands::ConsoleHooks& console,
    sim::core::cache::ObjectCache& cache
) {
    constexpr int32_t logo_token = 1, slot_token = 2;
    constexpr uint8_t system_channel = 2;
    const auto read = [&](int32_t index) { return seat_token(command, console, index, 0); };
    if (read(logo_token) >= 0 && read(logo_token) < OA_KINGDOMS_PLAYER_COUNT &&
        live_command_seat(command_seat(session.game, static_cast<uint8_t>(read(slot_token))))) {
        const auto colour = static_cast<uint8_t>(read(logo_token));
        const auto slot = static_cast<uint32_t>(read(slot_token));
        if (command_seat(session.game, slot)) {
            session.info[slot].colour = colour;
            sim::core::cache::sim_rebuild_object_cache(cache);
            return;
        }
    }
    if (!session.hooks.chat)
        not_implemented("net_handle_chat");
    session.hooks.chat(
        session.hooks.context, "Invalid logo setting", system_channel, 0, OA_KINGDOMS_PLAYER_COUNT
    );
}

void net_set_local_and_periodic_seat(
    KingdomsGame& game,
    const sim::core::commands::ConsoleCommand& command,
    const sim::core::commands::ConsoleHooks& console
) {
    const auto read = [&] { return seat_token(command, console, 1, 0); };
    if (!live_command_seat(command_seat(game, static_cast<uint8_t>(read()))))
        return;
    const auto* seat = command_seat(game, static_cast<uint32_t>(read()));
    if (!seat || !seat_lookup::simulated_here<KingdomsPlayer, TransferSeatAccess>(
                     *seat, transfer_seat_rules
                 ))
        return;
    game.local_seat = static_cast<uint8_t>(read());
    game.periodic_seat = static_cast<uint8_t>(read());
}

void net_broadcast_pause_toggle(RecordSession& session) {
    constexpr uint8_t speed_record = 0x18;
    auto& game = session.game;
    game.pause_bit ^= OA_KINGDOMS_PAUSE_BIT;
    const wire::PairMessage message{
        speed_record, 0, static_cast<uint8_t>(game.pause_bit & OA_KINGDOMS_PAUSE_BIT)
    };
    const auto sender = seat_lookup::first_machine_player_id<KingdomsPlayer, TransferSeatAccess>(
        transfer_seats(game), transfer_seat_rules
    );
    net_broadcast_guaranteed(
        session, sender, std::bit_cast<std::array<uint8_t, sizeof(message)>>(message)
    );
}

void net_send_speed(
    RecordSession& session,
    sim::core::commands::GameSpeed& speed,
    int32_t value,
    bool send,
    const SpeedHooks& hooks
) {
    constexpr int32_t slowest = 0, fastest = 20, normal = 10, network_slowest = 1;
    constexpr int32_t network_game = 3, in_play = 3;
    constexpr uint8_t speed_record = 0x18, chat_kind = 2, chat_seat = 10;
    const auto required = [](auto hook, const char* name) {
        if (!hook)
            not_implemented(name);
        return hook;
    };
    value = std::clamp(value, slowest, fastest);
    if (send && required(hooks.online_speed_fixed, "core_launched_from_boneyards")(hooks.context))
        return;
    if (required(hooks.mission_kind, "sim_mission_first_dword")(hooks.context) == network_game &&
        value < network_slowest)
        value = network_slowest;
    if (value == speed.target)
        return;
    const auto lookup = required(hooks.lookup_text, "boneyards_lookup_sorted_string");
    char line[100]{};
    const int32_t step = value - normal;
    if (step == 0)
        std::snprintf(line, sizeof line, "%s", lookup(hooks.context, "Game Speed Normal"));
    else
        std::snprintf(
            line,
            sizeof line,
            "%s  %c%d\n",
            lookup(hooks.context, "Game Speed"),
            step < 1 ? ' ' : '+',
            static_cast<int>(step)
        );
    required(hooks.post_text, "net_handle_chat")(hooks.context, line, chat_kind, 0, chat_seat);
    speed.live = value;
    speed.target = value;
    auto& game = session.game;
    if (game.match_phase != in_play || !send)
        return;
    const wire::PairMessage message{speed_record, 1, static_cast<uint8_t>(value)};
    const auto sender = seat_lookup::first_machine_player_id<KingdomsPlayer, TransferSeatAccess>(
        transfer_seats(game), transfer_seat_rules
    );
    net_broadcast_guaranteed(
        session, sender, std::bit_cast<std::array<uint8_t, sizeof(message)>>(message)
    );
}

void net_confirm_reject_code_9(
    Session& session, uint8_t enabled, int32_t selected, int32_t choice, const RejectHooks& hooks
) {
    constexpr int32_t yes = 4, no = 8;
    constexpr uint8_t reason = 9;
    if (!enabled)
        return;
    if (choice == yes)
        net_send_reject(
            session, transfer_seat_id(session.game, static_cast<uint8_t>(selected)), reason
        );
    else if (choice != no)
        return;
    if (!hooks.open_control_or_reject)
        not_implemented("ui_open_control_or_reject");
    hooks.open_control_or_reject(hooks.context);
}

namespace {
namespace bytes = oa::base::bytes;
constexpr uint8_t file_type = 0x2e;
constexpr uint8_t request_file = 1;
constexpr uint8_t refuse_file = 2;
constexpr uint8_t file_data = 3;
constexpr uint32_t missing_file = 0;
constexpr uint32_t invalid_path = 1;
constexpr oa_ref32 transfer_buffer = 1;

/// Builds a fixed-length packet prefix.
TransferHeader transfer_header(uint16_t size, uint8_t subtype) {
    TransferHeader header{file_type, {}, subtype};
    bytes::store_le16(header.length, size);
    return header;
}

/// Copies only a complete record prefix.
bool read_transfer_header(std::span<const uint8_t> packet, TransferHeader& header) {
    if (packet.size() < sizeof(header))
        return false;
    std::memcpy(&header, packet.data(), sizeof(header));
    const auto size = bytes::load_le16(header.length);
    return header.type == file_type && size >= sizeof(header) && size <= packet.size();
}

/// Requires the file service at the point of use.
template <class Function>
Function file_service(Function function, const char* name) {
    if (!function)
        not_implemented(name);
    return function;
}

/// Finds the last backslash, retaining it when creating the parent directories.
bool save_download(const TransferHooks& files, const RecvData& receiver, const uint8_t* data) {
    char directory[sizeof(receiver.name)]{};
    std::memcpy(directory, receiver.name, sizeof(directory));
    if (auto* slash = std::strrchr(directory, '\\'))
        slash[1] = '\0';
    file_service(files.directories, "vfs_create_directories")(files.context, directory);
    const auto file =
        file_service(files.create, "vfs_open_wrapped_file")(files.context, receiver.name);
    if (!file)
        return false;
    file_service(files.write, "write download")(files.context, file, {data, receiver.offset});
    file_service(files.close, "vfs_close_locked_file")(files.context, file);
    return true;
}

/// Returns completion for the active direction.
bool file_complete(const FileTransfer& file) {
    return std::visit([](const auto& state) { return state.total == state.offset; }, file.state);
}

/// Reports whole percent complete. An empty file has no outstanding bytes, so it
/// contributes 100 in either direction without dividing by zero.
uint8_t file_progress(const FileTransfer& file) {
    constexpr uint32_t percent = 100;
    return std::visit(
        [](const auto& state) {
            return static_cast<uint8_t>(
                state.total ? state.offset * percent / state.total : percent
            );
        },
        file.state
    );
}
} // namespace

void net_construct_data_xmit(DataXmit& link, uint32_t peer) {
    link.peer = peer;
    link.kind = TransferKind::base;
}

bool net_send_data_xmit_buffer(
    RecordSession& session, const DataXmit& link, std::span<const uint8_t> packet
) {
    TransferHeader header{};
    if (!read_transfer_header(packet, header))
        return false;
    const auto sender = seat_lookup::first_id_with_status<KingdomsPlayer, TransferSeatAccess>(
        transfer_seats(session.game), human_status, transfer_seat_rules
    );
    if (!session.hooks.directed)
        not_implemented("net_send_directed");
    session.hooks.directed(
        session.hooks.context, sender, link.peer, packet.first(bytes::load_le16(header.length))
    );
    return true;
}

void net_send_file_chunk(RecordSession& session, FileTransfer& transfer) {
    auto& sender = std::get<SendData>(transfer.state);
    // The full packet goes on the wire. Keep the tail clear even after a longer send.
    FileChunk chunk{};
    const uint32_t count = std::min<uint32_t>(sender.total - sender.offset, sizeof(chunk.data));
    chunk.header = transfer_header(sizeof(chunk), file_data);
    bytes::store_le32(chunk.total, sender.total);
    bytes::store_le16(chunk.count, static_cast<uint16_t>(count));
    if (count)
        std::memcpy(chunk.data, transfer.bytes.get() + sender.offset, count);
    net_send_data_xmit_buffer(
        session, sender.link, std::bit_cast<std::array<uint8_t, sizeof(chunk)>>(chunk)
    );
    sender.offset += count;
}

bool net_construct_send_data_for_request(
    TransferSession& session, FileTransfer& transfer, const char* name, uint8_t slot
) {
    auto& sender = transfer.state.emplace<SendData>();
    net_construct_data_xmit(sender.link, transfer_seat_id(session.delivery.game, slot));
    sender.link.kind = TransferKind::sending;
    const auto& files = session.files;
    const auto file = file_service(files.open, "vfs_open_rb_loose_first")(files.context, name);
    if (!file)
        return false;
    sender.total = file_service(files.size, "file size")(files.context, file);
    const auto close = file_service(files.close, "vfs_close_locked_file");
    if (sender.total > session.max_file_bytes) {
        close(files.context, file);
        return false;
    }
    std::unique_ptr<uint8_t[]> data(new (std::nothrow) uint8_t[sender.total]);
    if (!data) {
        close(files.context, file);
        return false;
    }
    const auto read = file_service(files.read, "vfs_read_locked_file")(
        files.context, file, {data.get(), sender.total}
    );
    close(files.context, file);
    // The file can shrink after the size check. Never make unread bytes available to send.
    if (read != sender.total)
        return false;
    transfer.bytes = std::move(data);
    sender.content = transfer_buffer;
    sender.offset = 0;
    net_send_file_chunk(session.delivery, transfer);
    return true;
}

void net_destroy_send_data(FileTransfer& transfer) {
    auto& sender = std::get<SendData>(transfer.state);
    if (sender.content)
        transfer.bytes.reset();
    sender.link.kind = TransferKind::base;
}

TransferResult net_log_bad_file_subtype(TransferHeader header) {
    // Report the diagnostic to the dispatcher. Neither case posts a chat message.
    return header.subtype == request_file ? TransferResult::duplicate : TransferResult::unexpected;
}

bool net_construct_recv_data_request(
    RecordSession& session,
    FileTransfer& transfer,
    std::string_view name,
    const KingdomsPlayer& seat
) {
    FileRequest request{};
    if (name.size() >= sizeof(request.name) || name.find('\0') != std::string_view::npos)
        return false;
    auto& receiver = transfer.state.emplace<RecvData>();
    net_construct_data_xmit(
        receiver.link, seat.status ? seat.directplay_id : transfer_seat_rules.absent_id
    );
    receiver.link.kind = TransferKind::receiving;
    receiver.total = UINT32_MAX;
    receiver.offset = 0;
    receiver.content = 0;
    if (!name.empty())
        std::memcpy(receiver.name, name.data(), name.size());
    request.header = transfer_header(sizeof(request), request_file);
    std::memcpy(request.name, receiver.name, name.size() + 1);
    return net_send_data_xmit_buffer(
        session, receiver.link, std::bit_cast<std::array<uint8_t, sizeof(request)>>(request)
    );
}

void net_destroy_recv_data(FileTransfer& transfer) {
    transfer.bytes.reset();
    std::get<RecvData>(transfer.state).link.kind = TransferKind::base;
}

TransferResult net_receive_file_chunk(
    TransferSession& session, FileTransfer& transfer, std::span<const uint8_t> packet
) {
    TransferHeader header{};
    if (!read_transfer_header(packet, header))
        return TransferResult::malformed;
    const auto length = bytes::load_le16(header.length);
    // The dispatcher passes rejection back to loading, which must stop the match.
    if (header.subtype == refuse_file)
        return length >= sizeof(FileRefusal) ? TransferResult::rejected : TransferResult::malformed;
    if (header.subtype != file_data)
        return TransferResult::unexpected;
    constexpr size_t prefix = offsetof(FileChunk, data);
    if (length < prefix || length > sizeof(FileChunk))
        return TransferResult::malformed;
    FileChunk chunk{};
    std::memcpy(&chunk, packet.data(), length);
    const uint32_t count = bytes::load_le16(chunk.count);
    if (count > length - prefix)
        return TransferResult::malformed;
    auto& receiver = std::get<RecvData>(transfer.state);
    if (!receiver.content) {
        const uint32_t total = bytes::load_le32(chunk.total);
        if (total > session.max_file_bytes)
            return TransferResult::unavailable;
        transfer.bytes.reset(new (std::nothrow) uint8_t[total]);
        if (!transfer.bytes)
            return TransferResult::unavailable;
        receiver.content = transfer_buffer;
        receiver.total = total;
    }
    if (receiver.offset > receiver.total || count > receiver.total - receiver.offset)
        return TransferResult::malformed;
    std::memcpy(transfer.bytes.get() + receiver.offset, chunk.data, count);
    receiver.offset += count;
    if (receiver.offset == receiver.total &&
        !save_download(session.files, receiver, transfer.bytes.get()))
        return TransferResult::unavailable;
    return TransferResult::ok;
}

void net_clear_file_transfer_slots(TransferSlots& slots) {
    for (auto& slot : slots)
        slot.reset();
}

void net_destroy_file_transfer_slots(TransferSlots& slots) {
    for (auto& slot : slots) {
        if (slot) {
            if (std::holds_alternative<SendData>(slot->state))
                net_destroy_send_data(*slot);
            else
                net_destroy_recv_data(*slot);
        }
        slot.reset();
    }
}

bool net_alloc_file_request_slot(
    TransferSession& session, std::string_view name, const KingdomsPlayer& seat
) {
    if (seat.index >= session.slots.size())
        return false;
    std::unique_ptr<FileTransfer> transfer(new (std::nothrow) FileTransfer{});
    if (transfer && !net_construct_recv_data_request(session.delivery, *transfer, name, seat))
        return false;
    auto& slot = session.slots[seat.index];
    slot = std::move(transfer);
    return slot != nullptr;
}

void net_service_pending_file_slots(TransferSession& session) {
    for (auto& slot : session.slots)
        if (slot && !file_complete(*slot) && std::holds_alternative<SendData>(slot->state))
            net_send_file_chunk(session.delivery, *slot);
}

uint8_t net_any_file_slot_pending(const TransferSlots& slots) {
    for (const auto& slot : slots)
        if (slot && !file_complete(*slot))
            return 1;
    return 0;
}

uint8_t net_lowest_file_slot_progress(const TransferSlots& slots) {
    constexpr uint8_t complete = 100;
    uint8_t lowest = complete;
    for (const auto& slot : slots)
        if (slot)
            lowest = std::min(lowest, file_progress(*slot));
    return lowest;
}

TransferResult
net_handle_file_transfer(TransferSession& session, std::span<const uint8_t> packet, uint8_t slot) {
    TransferHeader header{};
    if (slot >= session.slots.size() || !read_transfer_header(packet, header))
        return TransferResult::malformed;
    auto& active = session.slots[slot];
    if (active) {
        if (std::holds_alternative<SendData>(active->state))
            return net_log_bad_file_subtype(header);
        return net_receive_file_chunk(session, *active, packet);
    }
    if (header.subtype != request_file)
        return TransferResult::unexpected;
    const auto length = bytes::load_le16(header.length);
    if (length > sizeof(FileRequest))
        return TransferResult::malformed;
    FileRequest request{};
    std::memcpy(&request, packet.data(), length);
    const auto* end =
        static_cast<const char*>(std::memchr(request.name, 0, length - sizeof(header)));
    if (!end)
        return TransferResult::malformed;
    const std::string_view name(request.name, static_cast<size_t>(end - request.name));
    uint32_t reason = invalid_path;
    if (name.find(':') == std::string_view::npos && name.find("..") == std::string_view::npos &&
        !name.starts_with('\\')) {
        const auto& files = session.files;
        const auto file =
            file_service(files.open, "vfs_open_rb_loose_first")(files.context, request.name);
        if (file) {
            file_service(files.close, "vfs_close_locked_file")(files.context, file);
            std::unique_ptr<FileTransfer> sender(new (std::nothrow) FileTransfer{});
            if (!sender ||
                !net_construct_send_data_for_request(session, *sender, request.name, slot))
                return TransferResult::unavailable;
            active = std::move(sender);
            return TransferResult::ok;
        }
        reason = missing_file;
    }
    FileRefusal refusal{};
    refusal.header = transfer_header(sizeof(refusal), refuse_file);
    bytes::store_le32(refusal.reason, reason);
    DataXmit destination{};
    net_construct_data_xmit(destination, transfer_seat_id(session.delivery.game, slot));
    net_send_data_xmit_buffer(
        session.delivery, destination, std::bit_cast<std::array<uint8_t, sizeof(refusal)>>(refusal)
    );
    return TransferResult::ok;
}

} // namespace oa::kingdoms::netgame::records
