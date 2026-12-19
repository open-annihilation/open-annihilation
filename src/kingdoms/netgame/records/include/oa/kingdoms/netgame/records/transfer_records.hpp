// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/kingdoms/media/video/display.hpp"
#include "oa/kingdoms/netgame/records/delivery.hpp"
#include "oa/kingdoms/netgame/records/session_records.hpp"
#include "oa/kingdoms/sim/core/commands.hpp"
#include "oa/netgame/transport/condenser.hpp"

#include <array>
#include <cstdint>
#include <memory>
#include <span>
#include <string_view>
#include <variant>

namespace oa::kingdoms::netgame::records {
/// Packet counts kept alongside the match's byte and datagram rates.
struct PacketRateCounts {
    uint32_t sampled_received{};
    uint32_t sampled_sent{};
    uint32_t received_rate{};
    uint32_t sent_rate{};
};

/// Formats the record, datagram and compression rates for the traffic display.
/// Refreshes the samples after at least 30 ticks of the display clock.
/// @param[in,out] traffic match counters and the most recent byte and datagram samples
/// @param[in,out] counts packet samples and rates for this match
/// @param display active display and its clock scale
/// @param clock time source for the display
/// @param[out] line space for the text, including its terminating zero
/// @quirk Both packet rates use the number of records received. A positive
/// count that rounds down to zero still displays as one.
void net_format_packet_rate_line(
    oa::netgame::TrafficStats& traffic,
    PacketRateCounts& counts,
    const media::video::DisplayTables& display,
    const media::video::ClockHooks& clock,
    std::span<char> line
);

/// Totals record counts and bytes for both directions over types 1 through 46.
/// @param traffic match counters to read
/// @quirk The totals are discarded. The match counters stay intact.
void net_sum_record_traffic(const oa::netgame::TrafficStats& traffic) noexcept;

/// Switches a live seat between local and computer control.
/// @param[in,out] session match with the seat and setup status handler
/// @param command console line naming the seat, defaulting to the local seat
/// @param console integer token reader, required
/// @quirk A remote seat switches to local control.
void net_toggle_seat_status(
    Session& session,
    const sim::core::commands::ConsoleCommand& command,
    const sim::core::commands::ConsoleHooks& console
);

/// Changes a live seat's colour and rebuilds the object cache.
/// @param[in,out] session match, resolved player setups and chat handler for invalid settings
/// @param command console line with the logo number and seat in that order
/// @param console integer token reader, required
/// @param[in,out] cache object cache resolved from the match
void net_set_slot_logo(
    Session& session,
    const sim::core::commands::ConsoleCommand& command,
    const sim::core::commands::ConsoleHooks& console,
    sim::core::cache::ObjectCache& cache
);

/// Moves local control and periodic updates to the same locally simulated seat.
/// @param[in,out] game match containing both seat indices
/// @param command console line naming the seat
/// @param console integer token reader, required
void net_set_local_and_periodic_seat(
    KingdomsGame& game,
    const sim::core::commands::ConsoleCommand& command,
    const sim::core::commands::ConsoleHooks& console
);

/// Toggles pause and broadcasts the new state with guaranteed delivery.
/// @param[in,out] session match and delivery state
void net_broadcast_pause_toggle(RecordSession& session);

/// What a speed change reads and announces besides the session.
struct SpeedHooks {
    void* context{};
    /// True when an online launch fixes the speed, so a local key cannot send one. Null is fatal.
    bool (*online_speed_fixed)(void*){};
    /// The current mission's kind; 3 is a network game. Null is fatal.
    int32_t (*mission_kind)(void*){};
    /// The displayed text for a label. Null is fatal.
    const char* (*lookup_text)(void*, const char* key){};
    /// Adds a line to the message list. Null is fatal.
    void (*post_text)(void*, const char* line, uint32_t kind, uint32_t code, uint8_t seat){};
};

/// Stores a new game speed, announces it and, when asked, tells the other players.
///
/// The speed is held to 0 through 20, and to at least 1 in a network game.
/// When asked to send and an online launch fixes the speed, nothing changes.
/// An unchanged speed does nothing. Otherwise the message list shows
/// "Game Speed Normal" at 10, or "Game Speed" with a signed step from 10, and
/// both the target and the live speed take the new value. While the match is
/// in play (phase 3) a requested send broadcasts it with guaranteed delivery.
/// @param[in,out] session match and delivery state
/// @param[in,out] speed target and live game speed
/// @param value requested speed
/// @param send whether the other players are told
/// @param hooks launch, mission, text and message services
void net_send_speed(
    RecordSession& session,
    sim::core::commands::GameSpeed& speed,
    int32_t value,
    bool send,
    const SpeedHooks& hooks
);

/// Continues the multiplayer controls after an answer to a rejection prompt.
struct RejectHooks {
    void* context{};
    /// Advances the queue in the menu and asks the next question or opens the controls.
    /// No result. An unset handler is fatal when the queue advances.
    void (*open_control_or_reject)(void*){};
};

/// Rejects the chosen player on confirmation and advances the menu on either answer.
/// @param[in,out] session match, outgoing packet and delivery services
/// @param enabled nonzero while the prompt can accept an answer
/// @param selected seat selected in the multiplayer controls
/// @param choice answer from the confirmation dialog
/// @param hooks menu holding the rejection queue
void net_confirm_reject_code_9(
    Session& session, uint8_t enabled, int32_t selected, int32_t choice, const RejectHooks& hooks
);

/// Direction of a live transfer. A released one retains only the peer.
enum class TransferKind : uint32_t { base, sending, receiving };

#pragma pack(push, 1)

struct DataXmit {
    TransferKind kind{};
    uint32_t peer{};
};

struct SendData {
    DataXmit link{};
    oa_ref32 content{}; ///< one for this transfer's buffer, zero for none
    uint32_t total{};
    uint32_t offset{};
};

struct RecvData {
    DataXmit link{};
    uint32_t total{};
    uint32_t offset{};
    oa_ref32 content{};
    char name[260]{};
};

/// Multi-byte packet fields are little-endian.
struct TransferHeader {
    uint8_t type{};
    uint8_t length[2]{};
    uint8_t subtype{};
};

struct FileRequest {
    TransferHeader header{};
    char name[256]{};
};

struct FileRefusal {
    TransferHeader header{};
    uint8_t reason[4]{};
};

struct FileChunk {
    TransferHeader header{};
    uint8_t total[4]{};
    uint8_t count[2]{};
    uint8_t data[512]{};
};

#pragma pack(pop)
OA_ASSERT_SIZE(DataXmit, 8);
OA_ASSERT_OFFSET(DataXmit, kind, 0);
OA_ASSERT_OFFSET(DataXmit, peer, 4);
OA_ASSERT_SIZE(SendData, 20);
OA_ASSERT_OFFSET(SendData, link, 0);
OA_ASSERT_OFFSET(SendData, content, 8);
OA_ASSERT_OFFSET(SendData, total, 12);
OA_ASSERT_OFFSET(SendData, offset, 16);
OA_ASSERT_SIZE(RecvData, 280);
OA_ASSERT_OFFSET(RecvData, link, 0);
OA_ASSERT_OFFSET(RecvData, total, 8);
OA_ASSERT_OFFSET(RecvData, offset, 12);
OA_ASSERT_OFFSET(RecvData, content, 16);
OA_ASSERT_OFFSET(RecvData, name, 20);
OA_ASSERT_SIZE(TransferHeader, 4);
OA_ASSERT_OFFSET(TransferHeader, type, 0);
OA_ASSERT_OFFSET(TransferHeader, length, 1);
OA_ASSERT_OFFSET(TransferHeader, subtype, 3);
OA_ASSERT_SIZE(FileRequest, 260);
OA_ASSERT_OFFSET(FileRequest, header, 0);
OA_ASSERT_OFFSET(FileRequest, name, 4);
OA_ASSERT_SIZE(FileRefusal, 8);
OA_ASSERT_OFFSET(FileRefusal, header, 0);
OA_ASSERT_OFFSET(FileRefusal, reason, 4);
OA_ASSERT_SIZE(FileChunk, 522);
OA_ASSERT_OFFSET(FileChunk, header, 0);
OA_ASSERT_OFFSET(FileChunk, total, 4);
OA_ASSERT_OFFSET(FileChunk, count, 8);
OA_ASSERT_OFFSET(FileChunk, data, 10);

/// File operations scoped to game folders. Every missing operation is fatal when reached.
struct TransferHooks {
    void* context{};
    /// Opens a loose file first, then searches archives. Returns a file slot or zero.
    oa_ref32 (*open)(void*, const char*){};
    /// Returns the open file's full byte count.
    uint32_t (*size)(void*, oa_ref32){};
    /// Fills the supplied buffer and returns the number of bytes read.
    uint32_t (*read)(void*, oa_ref32, std::span<uint8_t>){};
    /// Creates the directories in the supplied path.
    void (*directories)(void*, const char*){};
    /// Opens a file for writing and returns its slot or zero.
    oa_ref32 (*create)(void*, const char*){};
    /// Writes the complete buffer to the open file.
    void (*write)(void*, oa_ref32, std::span<const uint8_t>){};
    /// Releases the file slot.
    void (*close)(void*, oa_ref32){};
};

/// Owns the bytes named by a single active sender or receiver.
struct FileTransfer {
    std::variant<SendData, RecvData> state{};
    std::unique_ptr<uint8_t[]> bytes{};
};

/// Each playable seat can hold one transfer during loading.
using TransferSlots = std::array<std::unique_ptr<FileTransfer>, OA_KINGDOMS_PLAYER_COUNT>;

/// Loading services. The owner sets the allocation limit for each file in bytes.
struct TransferSession {
    RecordSession& delivery;
    uint32_t max_file_bytes{};
    TransferHooks files{};
    TransferSlots slots{};
};

/// A rejected download ends loading. Other invalid packets leave the match running.
enum class TransferResult { ok, malformed, unavailable, rejected, duplicate, unexpected };

/// Initialises a transfer with its destination.
/// @param[out] link connection to initialise
/// @param peer destination player id
void net_construct_data_xmit(DataXmit& link, uint32_t peer);

/// Sends the length specified by the record from the first human seat.
/// @param[in,out] session delivery state
/// @param link transfer destination
/// @param packet record bytes including the length
/// @return false for a truncated or invalid record
bool net_send_data_xmit_buffer(
    RecordSession& session, const DataXmit& link, std::span<const uint8_t> packet
);

/// Sends the next block and advances the file position after delivery.
/// @param[in,out] session delivery state
/// @param[in,out] transfer sender and its file contents
/// @quirk Even the final partial block travels in a full-size packet.
void net_send_file_chunk(RecordSession& session, FileTransfer& transfer);

/// Loads a requested file and immediately sends its first block.
/// @param[in,out] session file and delivery services
/// @param[out] transfer sender to initialise
/// @param name terminated name within the game folders
/// @param slot seat requesting the file
/// @return false if the file could not be read into the allowed space
bool net_construct_send_data_for_request(
    TransferSession& session, FileTransfer& transfer, const char* name, uint8_t slot
);

/// Releases a sender's file buffer.
/// @param[in,out] transfer sender to release
void net_destroy_send_data(FileTransfer& transfer);

/// Diagnoses a packet received by a sender.
/// @param header incoming record header
/// @return duplicate for a second request or unexpected for any other subtype
TransferResult net_log_bad_file_subtype(TransferHeader header);

/// Starts an incoming transfer by sending a file request.
/// @param[in,out] session delivery state
/// @param[out] transfer receiver to initialise
/// @param name file name to retain and request
/// @param seat player supplying the file
/// @return false if the name cannot be sent
bool net_construct_recv_data_request(
    RecordSession& session,
    FileTransfer& transfer,
    std::string_view name,
    const KingdomsPlayer& seat
);

/// Releases a receiver's download buffer.
/// @param[in,out] transfer receiver to release
void net_destroy_recv_data(FileTransfer& transfer);

/// Appends a block and saves a completed download.
/// @param[in,out] session file services and download limit
/// @param[in,out] transfer receiver and its buffer
/// @param packet complete refusal or data record
/// @return result for the loading screen, including rejection that ends the game
/// @quirk Only the first block supplies the total size.
TransferResult net_receive_file_chunk(
    TransferSession& session, FileTransfer& transfer, std::span<const uint8_t> packet
);

/// Clears the transfer table at the start of loading.
/// @param[out] slots one entry for each playable seat
void net_clear_file_transfer_slots(TransferSlots& slots);

/// Releases all live transfers in seat order.
/// @param[in,out] slots sender and receiver table
void net_destroy_file_transfer_slots(TransferSlots& slots);

/// Requests a file and installs its receiver under the supplying seat.
/// @param[in,out] session loading state and delivery services
/// @param name file name to request
/// @param seat player supplying the file
/// @return true when the receiver was installed
bool net_alloc_file_request_slot(
    TransferSession& session, std::string_view name, const KingdomsPlayer& seat
);

/// Advances each unfinished sender by one chunk in seat order.
/// @param[in,out] session loading state and delivery services
void net_service_pending_file_slots(TransferSession& session);

/// Checks whether loading still has a file to send or receive.
/// @param slots transfers in seat order
/// @return one on the first incomplete transfer or zero when all are finished
uint8_t net_any_file_slot_pending(const TransferSlots& slots);

/// Finds the least advanced transfer.
/// @param slots transfers in seat order
/// @return lowest whole percentage, starting at 100 for an empty table
/// @quirk The byte count times 100 wraps at 32 bits before division.
uint8_t net_lowest_file_slot_progress(const TransferSlots& slots);

/// Routes a download record to a live transfer or answers a new request.
/// @param[in,out] session loading state, file and delivery services
/// @param packet record beginning with the type byte
/// @param slot seat that sent the packet
/// @return handling result, including rejections and invalid lengths
TransferResult
net_handle_file_transfer(TransferSession& session, std::span<const uint8_t> packet, uint8_t slot);

} // namespace oa::kingdoms::netgame::records
