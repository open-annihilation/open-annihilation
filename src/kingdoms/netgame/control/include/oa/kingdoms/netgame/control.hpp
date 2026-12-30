// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Stall timeout, seat drop, host handover, integrity notices and map transfer
// bindings for a Kingdoms network match.
#pragma once

#include "oa/kingdoms/core/game.hpp"
#include "oa/kingdoms/core/ui.hpp"
#include "oa/kingdoms/netgame/records/session_records.hpp"
#include "oa/kingdoms/netgame/records/transfer_records.hpp"
#include "oa/kingdoms/ui/frontend/dialogs.hpp"
#include "oa/kingdoms/ui/frontend/reject.hpp"

#include <cstdint>
#include <filesystem>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace oa {
class AssetStore;
}

namespace oa::kingdoms::netgame::control {

/// Rejection code broadcast when a remote seat stalls past its grace period.
inline constexpr uint8_t stall_reject_reason = 6;

/// Extra seconds added to `multi_timeout_secs` before a stalled seat is dropped.
inline constexpr int32_t stall_grace_seconds = 20;

/// Scaled display clock ticks per second used by the stall countdown.
inline constexpr int32_t stall_clock_divisor = 30;

/// The largest map a room sends or takes, 4 MiB. The largest one known, " Shiaugh Lakes.kmp" of
/// the released game, has 175,986 bytes. The sender announces the size and the receiver sets
/// that much memory aside, so the announcement must not choose the amount.
inline constexpr uint32_t max_transfer_file_bytes = 4u * 1024 * 1024;

/// Services called by `net_drop_stalled_player`. Any missing service ends the
/// program and names the missing call when reached.
struct StallDropHooks {
    void* context{};
    /// Resolves a DirectPlay id to its seat, or null when absent.
    KingdomsPlayer* (*find_player)(void* context, uint32_t id){};
    /// Reads the scaled display clock (30 ticks per second).
    uint32_t (*scaled_clock)(void* context){};
    /// Finds a named child widget of the reject dialogue.
    KingdomsWindow* (*find_child)(
        void* context, ui::frontend::RejectPlayer& dialog, const char* name, const char* kind
    ){};
    /// Resolves a localized format template for a key string.
    const char* (*lookup_text)(void* context, const char* key){};
    /// Writes the formatted countdown line into the message static widget.
    void (*set_caption)(void* context, KingdomsWindow* widget, const char* text, int32_t style){};
    /// Broadcasts a rejection record with the given player id and reason byte.
    void (*send_reject)(void* context, uint32_t id, uint8_t reason){};
};

/// Services called by `net_drop_player`. Any missing service ends the program
/// and names the missing call when reached.
struct DropPlayerHooks {
    void* context{};
    /// Resolves a DirectPlay id to its seat, or null when absent.
    KingdomsPlayer* (*find_player)(void* context, uint32_t id){};
    /// Resets seat alliance caches; called with 0 before clearing a seat.
    void (*reset_alliances)(void* context, uint8_t full){};
    /// Sets the departing seat's team byte (4 for none) and refreshes setups.
    void (*clear_team)(void* context, KingdomsPlayer& player, uint8_t team){};
    /// Resolves a DirectPlay id to its seat index (0..9, or 10 when absent).
    uint8_t (*find_slot)(void* context, uint32_t id){};
    /// Destroys every unit belonging to the given seat index.
    void (*destroy_units)(void* context, uint8_t slot){};
    /// Updates the seat's controller status and setup role byte.
    void (*set_status)(void* context, KingdomsPlayer& player, uint8_t status){};
    /// Removes a local or computer seat's player from the transport session.
    void (*remove_player)(void* context, uint32_t id){};
    /// Returns the seat's colour to the room's free colour table.
    void (*release_colour)(void* context, KingdomsPlayer& player){};
    /// Returns the active mission kind (3 for a network match).
    int32_t (*mission_kind)(void* context){};
    /// Submits a match status report (event 3, route 3 in a network match).
    void (*submit_report)(void* context, int32_t event, uint8_t routes){};
    /// Assigns the host mark to the remaining human seat with the highest id.
    void (*designate_host)(void* context){};
    /// Completes the alliance reset scope after the seat has been cleared.
    void (*finish_reset)(void* context){};
};

/// Window and text services supplied by the match UI for the reject dialogue.
/// Every service reached is required; an unset hook ends the program naming the call.
struct StallUiHooks {
    void* context{};
    /// Returns the open RejectPlayer dialog record on screen, or null when closed.
    ui::frontend::RejectPlayer* (*find_dialog)(void* context){};
    /// Opens the Reject.gui dialog for `player_id` and returns its RejectPlayer record.
    ui::frontend::RejectPlayer* (*open_dialog)(void* context, uint32_t player_id){};
    /// Finds a named child widget inside the open RejectPlayer dialog.
    KingdomsWindow* (*find_child)(
        void* context, ui::frontend::RejectPlayer& dialog, const char* name, const char* kind
    ){};
    /// Looks up a localized format string in the game's translation table.
    const char* (*lookup_text)(void* context, const char* key){};
    /// Writes the formatted countdown line into the dialog's child widget.
    void (*set_caption)(void* context, KingdomsWindow* widget, const char* text, int32_t style){};
    /// Closes and releases the open RejectPlayer dialog after its close byte is set.
    void (*close_dialog)(void* context, ui::frontend::RejectPlayer& dialog){};
};

/// Tracks an active stall countdown dialogue for one network match.
struct StallMonitor {
    /// Scaled clock saved while paused, acting as a floor under each seat's sample.
    uint32_t reject_clock{};
    /// Owns the reject dialogue storage slot tracked by `ui_open_reject_player`.
    ui::frontend::RejectDialogueState state{};
};

/// Open-file table backing 0x2E map transfers during loading. It serves one file, the one
/// offered, and none until then.
class MapTransferStore {
  public:

    /// Binds the asset store used to serve map requests and the directory where
    /// downloaded maps are saved.
    /// @param assets mounted game archives and loose files, or null for loose-only
    /// @param root directory under which requested loose files and downloads live
    /// @param max_bytes maximum file size accepted on read or write
    void configure(
        const oa::AssetStore* assets,
        std::filesystem::path root,
        uint32_t max_bytes = max_transfer_file_bytes
    );

    /// Names the only file other players may ask for. Every other name is unavailable to them.
    /// @param path relative path using forward or back slashes, empty to offer nothing
    void offer(std::string_view path);

    /// Opens the offered file, a loose one under the root directory first, then one
    /// from the mounted archives. Rejects path traversal and drive prefixes.
    /// @param name relative path using forward or back slashes, in any letter case
    /// @return one-based slot reference, or 0 if unavailable or not the file offered
    [[nodiscard]] oa_ref32 open_read(const char* name);

    /// @param slot one-based open slot reference
    /// @return total byte count of the open read slot, or 0 for an invalid slot
    [[nodiscard]] uint32_t size(oa_ref32 slot) const noexcept;

    /// Copies bytes from an open read slot into the caller's buffer.
    /// @param slot one-based open slot reference
    /// @param destination buffer to fill
    /// @return number of bytes copied
    [[nodiscard]] uint32_t read(oa_ref32 slot, std::span<uint8_t> destination) const noexcept;

    /// Creates parent directories for a relative path under the download root.
    /// @param path relative directory path
    void create_directories(const char* path) const;

    /// Opens a write slot for a relative path under the download root.
    /// @param name relative file path
    /// @return one-based slot reference, or 0 if invalid
    [[nodiscard]] oa_ref32 open_write(const char* name);

    /// Writes the completed download buffer to disk for a write slot.
    /// @param slot one-based open write slot reference
    /// @param bytes complete file contents
    void write(oa_ref32 slot, std::span<const uint8_t> bytes);

    /// Releases an open read or write slot.
    /// @param slot one-based slot reference
    void close(oa_ref32 slot) noexcept;

  private:

    enum class Mode : uint8_t { free, read, write };

    struct Slot {
        Mode mode{Mode::free};
        std::filesystem::path target{};
        std::vector<uint8_t> data{};
    };

    /// Resolves a one-based open slot matching the requested transfer mode.
    /// @param slot one-based handle
    /// @param mode required slot mode (`Mode::read` or `Mode::write`)
    /// @return pointer to the open slot, or null when invalid or mismatched
    [[nodiscard]] const Slot* find_slot(oa_ref32 slot, Mode mode) const noexcept;

    /// Claims a freed slot or appends a new one and returns its one-based handle.
    [[nodiscard]] oa_ref32 claim_slot(Slot slot);

    const oa::AssetStore* assets_{};
    std::filesystem::path root_{};
    std::string offered_{}; ///< normalized, empty while nothing is offered
    uint32_t max_bytes_{max_transfer_file_bytes};
    std::vector<Slot> slots_{};
};

/// Updates the stall rejection countdown for a silent remote seat and sends a
/// reason-6 rejection when the remaining time falls below one second.
///
/// The remaining time in seconds is
/// `multi_timeout_secs - signed(now - clock_sample) / 30 + 20`. When the seat
/// is occupied and mirrored (status 3), the formatted countdown line is written
/// to the dialogue's Message static child, and once the remainder is less than
/// 1 the dialogue sends rejection reason 6 and marks itself closed.
///
/// @param[in,out] dialog active reject dialogue holding the target player id
/// @param settings match settings supplying `multi_timeout_secs`
/// @param hooks seat lookup, scaled clock, widget caption and reject sender
void net_drop_stalled_player(
    ui::frontend::RejectPlayer& dialog,
    const KingdomsMatchSettings& settings,
    const StallDropHooks& hooks
);

/// Clears an occupied seat after a rejection or disconnect, destroying its
/// units, updating player count and alliance rows, and handing host ownership
/// to the highest remaining human id when the host leaves during play.
///
/// During play (match phase 3), local and computer seats keep their slot
/// occupancy and id while remote seats are cleared; outside play every dropped
/// seat is cleared and returns its colour, and local/computer seats are removed
/// from the transport session.
///
/// @param[in,out] game match state holding seats, player count and phase
/// @param[in,out] info player setup blocks indexed by seat
/// @param id DirectPlay id of the seat being dropped
/// @param hooks seat lookup, unit sweep, transport removal and host handover
void net_drop_player(
    KingdomsGame& game,
    std::span<KingdomsPlayerInfo, OA_KINGDOMS_PLAYER_RECORD_COUNT> info,
    uint32_t id,
    const DropPlayerHooks& hooks
);

/// Formats the chat notice for a received 0x23 integrity record or 0x1A
/// disconnect record.
///
/// When `mismatch` is true, writes `"<name> has modified his executable.  Game
/// integrity breached."` (which the dispatcher posts twelve times on channel 8).
/// When `mismatch` is false, writes `"Player <name> has disconnected"`.
///
/// @param player seat named by the record
/// @param mismatch true for record 0x23, false for record 0x1A
/// @param[out] buffer caller-owned destination buffer
/// @return view of the formatted text inside `buffer`
[[nodiscard]] std::string_view
format_session_notice(const KingdomsPlayer& player, bool mismatch, std::span<char> buffer) noexcept;

/// Runs the per-dispatch stall scan and, while a remote seat is past
/// `multi_timeout_secs`, steps its countdown through the real RejectPlayer
/// window and broadcasts a reason-6 drop once the 20-second grace period expires.
///
/// @param[in,out] monitor persistent timeout dialogue state for this match
/// @param settings match settings (`can_drop_player` and `multi_timeout_secs`)
/// @param[in,out] session active record session used to read seats and send 0x19
/// @param scaled_clock current scaled display clock (30 ticks per second)
/// @param ui frontend window, child lookup, text table and caption services
void poll_stall_timeout(
    StallMonitor& monitor,
    const KingdomsMatchSettings& settings,
    records::Session& session,
    uint32_t scaled_clock,
    const StallUiHooks& ui
);

/// Configures `transfer` with file hooks backed by `store` for 0x2E
/// map downloads during loading.
///
/// @param[in,out] transfer session whose `max_file_bytes` and `files` hooks are set
/// @param[in,out] store open-file table that must outlive `transfer`
/// @param assets mounted game archives and loose files, or null
/// @param download_root directory for loose maps and saved downloads
void bind_map_transfer(
    records::TransferSession& transfer,
    MapTransferStore& store,
    const oa::AssetStore* assets,
    std::filesystem::path download_root
);

} // namespace oa::kingdoms::netgame::control
