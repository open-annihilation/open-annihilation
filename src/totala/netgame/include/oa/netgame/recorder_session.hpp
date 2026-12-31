// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

// The recorder's session as every machine running it keeps it: the host's
// options (autopause, commander warp, the speed lock), each player's
// recorder protocol, warp-done, readiness and shared camera, and the prebuilt
// base. The battle room fills it and hands it to the match.

#include "oa/core/world.h"
#include "oa/netgame/recorder_commands.hpp"
#include "oa/netgame/recorder_messages.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>
#include <vector>

namespace oa::netgame {

/// The lowest game speed the recorder allows without a lock.
inline constexpr uint8_t recorder_speed_floor = 0;
/// The highest game speed the recorder allows without a lock.
inline constexpr uint8_t recorder_speed_ceiling = 20;
/// The lock's limits are typed relative to normal speed (10).
inline constexpr uint8_t recorder_speed_lock_offset = 10;

/// The most entries a prebuilt base table holds: entry numbers run from 0 to 1000.
inline constexpr std::size_t recorder_base_entry_count = 1001;

/// One building of a prebuilt base (setup.recorder-prebuilt-base).
struct RecorderBaseEntry {
    uint16_t unit_type{}; ///< the unit type index its creation record carries
    int16_t offset_x{};   ///< map pixels east of the base's centre
    int16_t offset_z{};   ///< map pixels south of the base's centre
    uint16_t health{};    ///< the health it is handed over with
};

/// The prebuilt base the host's recorder builds (setup.recorder-prebuilt-base).
///
/// The table lists per_side buildings for each side: ARM's are entries 1 to
/// per_side, CORE's entries per_side + 1 to 2 * per_side.
struct RecorderBase {
    std::array<RecorderBaseEntry, recorder_base_entry_count> entries{};
    int32_t per_side{}; ///< buildings a side's base holds
    /// Prebuilt bases may still be offered this session; .baseoff turns them
    /// off until the game is hosted again.
    bool enabled{true};
    /// By slot: the player may still have its base built (.base offers one to
    /// each player in the battle room; it is used up once built).
    bool available[OA_PLAYER_COUNT]{};
    /// By slot: the whole part of the x, y and z of the second unit the
    /// player created, the base's centre; x 0 while none is known.
    std::array<std::array<uint16_t, 3>, OA_PLAYER_COUNT> centre{};
};

/// The outcome of reading a prebuilt base file.
enum class RecorderBaseRead : uint8_t {
    read,         ///< every building line was read
    bad_count,    ///< the first line is not a number of buildings
    bad_entry,    ///< a line's first number, the entry's number, is missing or past 1000
    bad_type,     ///< a line's second number, the unit type, is missing or past 65535
    bad_offset_x, ///< a line's third number is missing or outside -32768..32767
    bad_offset_z, ///< a line's fourth number is missing or outside -32768..32767
    bad_health,   ///< a line's fifth number, before its ';', is missing or past 65535
};

/// Reads a prebuilt base file into a base table.
///
/// The file is lines of text. Empty lines and lines starting with ';' are
/// skipped. The first other line is the number of buildings a side's base
/// holds; every line after it is one building, "entry type x z health;":
/// five numbers, the first four each followed by one space and the fifth by
/// ';'. A number may be signed and may be hexadecimal after '$'. Each
/// building goes to its entry number; entries the file does not list keep
/// what they held. Reading stops at the first line in error, keeping what was
/// read before it.
///
/// @param text the file's contents
/// @param[in,out] base the table; its per_side and entries change
/// @return read, or what was wrong with the first line in error
[[nodiscard]] RecorderBaseRead
recorder_read_base(std::string_view text, RecorderBase& base) noexcept;

/// Fills a base table with the standard base, used when .base names no file.
///
/// Fifteen buildings a side, by 3.1c's unit type indices: the same layout
/// for ARM (entries 1 to 15) and CORE (16 to 30).
///
/// @param[in,out] base the table
void recorder_standard_base(RecorderBase& base) noexcept;

/// Returns the line the host's recorder answers a base file in error with.
///
/// @param outcome the outcome of recorder_read_base
/// @return "Erroneous number of possible buildings", "Erroneous base file1" to "...5", or empty for read
[[nodiscard]] const char* recorder_base_read_text(RecorderBaseRead outcome) noexcept;

/// The kinds of version report a player can ask every machine for, from the
/// private channel's first report request.
inline constexpr std::size_t version_report_kinds = 5;

/// The rules archive a machine names in its version reports.
struct VersionArchive {
    char name[40]{}; ///< its file name; empty for none
    uint32_t crc{};  ///< the CRC-32 of the whole file
};

/// The recorder's state of one session.
struct RecorderSession {
    RecorderHostOptions options{}; ///< as the host set them
    uint8_t
        peer_protocol[OA_PLAYER_COUNT]{}; ///< by slot: each player's recorder protocol, 0 for none
    bool host_options_sent[OA_PLAYER_COUNT]{}; ///< host: the options went to that slot's machine
    bool warp_done[OA_PLAYER_COUNT]{};
    bool ready[OA_PLAYER_COUNT]{}; ///< by slot: the player voted ready
    /// By slot: the centre of the player's camera its machine last sent, in map pixels.
    uint16_t camera_x[OA_PLAYER_COUNT]{};
    uint16_t camera_y[OA_PLAYER_COUNT]{};
    /// By slot: the player's machine sent its camera and has not turned sharing off since.
    bool camera_shared[OA_PLAYER_COUNT]{};
    /// .sharemappos turned this machine's camera sharing off; sharing starts on.
    bool local_camera_hidden{};
    /// This machine's camera centre, in map pixels, once the view has reported one.
    bool local_camera_known{};
    uint16_t local_camera_x{};
    uint16_t local_camera_y{};
    /// The camera centre this machine last sent, and when; local_camera_sent
    /// is false until one goes out again.
    bool local_camera_sent{};
    uint16_t sent_camera_x{};
    uint16_t sent_camera_y{};
    uint32_t sent_camera_time{};
    uint32_t cheat_mask[OA_PLAYER_COUNT]{};
    bool start_paused{};        ///< the game started paused by autopause or commander warp
    bool autopause_holding{};   ///< only the host may unpause until the host first does
    bool warp_released{};       ///< every player's warp is done and the game was unpaused
    bool fake_watch{};          ///< the local player asked to watch while seated
    uint32_t fake_watch_tick{}; ///< the tick that watch starts at
    char record_name[32]{};     ///< the name .record asked to record to; empty for none
    bool watchers_ready{};      ///< after .votego or .forcego, watchers count as ready
    /// The lines this machine answers .report with, such as "*** Name uses Program 1.0".
    char program[48]{};
    /// The archive this machine names in its version reports (network.version-reports).
    VersionArchive archive{};
    /// When each kind of version report was last given, in connection time plus 1; 0 for never.
    uint32_t version_report_time[version_report_kinds]{};
    RecorderBase base{}; ///< the prebuilt base the host offers (.base)
};

/// Where the recorder's claim on a silent player's units stands on this
/// machine (sharing.recorder-take-give).
enum class RecorderTakeState : uint8_t {
    idle = 0,          ///< nobody claims
    claimed_older = 1, ///< a player whose recorder is protocol 3 or 4 claims
    /// A player whose recorder is older than protocol 3 claims; one with no
    /// recorder has its empty slots die at the next reject.
    claimed_plain = 2,
    claimed = 3, ///< another player's recorder claims, or this machine's claim was taken over
    taking = 4,  ///< this machine's player is taking a silent player's units
};

/// The recorder's claim on a silent player's units, as this machine keeps it
/// (sharing.recorder-take-give).
struct RecorderTake {
    RecorderTakeState state{RecorderTakeState::idle};
    char claimant[32]{}; ///< the player the claim is under
    int32_t takes{};     ///< takes this machine still carries out
    /// By slot: that player lets this machine's player take its units, by
    /// .give or by allying with it.
    bool granted[OA_PLAYER_COUNT]{};
    bool allied
        [OA_PLAYER_COUNT]{}; ///< by slot: the player's last alliance record allied this machine
    /// By slot: the next place in that player's unit block a take hands
    /// over, counted from 1 at the block's first unit; 0 while none is taken.
    uint32_t cursor[OA_PLAYER_COUNT]{};
    /// Damage records that kill the unused unit slots of a player with no
    /// recorder that asked to take, sent with the next reject record.
    std::vector<uint8_t> kill_records;
};

/// The claims to one silent player's units while the others may still claim them.
struct TakeElection {
    /// The game tick each player claimed at, by slot; none for no claim.
    std::array<std::optional<int32_t>, OA_PLAYER_COUNT> claims{};
    int32_t closes_at{}; ///< the game tick the earliest claim wins at
    bool open{};
    bool commander{}; ///< this machine's player asked for the commander too
};

/// Returns the speed range the session's lock leaves of the rules' range.
///
/// Without the lock that is the rules' range. With it each of the lock's
/// limits, typed relative to normal, becomes the speed 10 above it, held
/// within the rules' range, and the highest is raised to the lowest when it
/// lies below it.
///
/// @param session the session
/// @param slowest the lowest speed the rules allow (WireRules::speed_min)
/// @param fastest the highest speed the rules allow, at least slowest (WireRules::speed_max)
/// @param[out] low the lowest speed; may be null
/// @param[out] high the highest speed; may be null
void recorder_speed_range(
    const RecorderSession& session, uint8_t slowest, uint8_t fastest, uint8_t* low, uint8_t* high
) noexcept;

/// Applies a host command to the session's options.
///
/// @param[in,out] session the session
/// @param line the command, from the host
/// @return true when the options changed
bool recorder_apply_host_command(
    RecorderSession& session, const RecorderCommandLine& line
) noexcept;

/// Writes the line a machine answers a version report request with (network.version-reports).
///
/// Every line names Open Annihilation, whatever part of another program was
/// asked about: the archive's own request names the archive too, and the
/// request for everything both.
///
/// @param session the session, which holds the program's line and the archive
/// @param player the answering player's name
/// @param request the private channel's request, 3 to 7
/// @param[out] out the line, NUL-terminated and cut between whole characters
/// @param capacity the bytes out has room for
/// @return false for another request, or with nothing to name
[[nodiscard]] bool version_report_line(
    const RecorderSession& session,
    std::string_view player,
    uint8_t request,
    char* out,
    std::size_t capacity
) noexcept;

/// Tells whether a version report may be given now, and notes that it is: each kind at most once a
/// second.
///
/// @param[in,out] session the session
/// @param request the private channel's request, 3 to 7
/// @param now connection time, 30 to the second
/// @return true when the report is due
[[nodiscard]] bool
version_report_due(RecorderSession& session, uint8_t request, uint32_t now) noexcept;

} // namespace oa::netgame
