// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

// The dot-commands players type as chat, such as ".record name". Both games'
// battle rooms read them here.

#include <cstddef>
#include <cstdint>
#include <string_view>

namespace oa::netgame {

/// The commands a recorder reads in chat lines, typed as ".name args".
enum class RecorderCommand : uint8_t {
    none,
    report,           ///< .report: every recorder answers with its program line
    players,          ///< .players: every recorder answers with the players it sees
    report_mod,       ///< .reportmod
    date,             ///< .date
    status,           ///< .status
    speed_lock,       ///< .syncon low high (host)
    speed_unlock,     ///< .syncoff (host)
    autopause,        ///< .autopause (host)
    vote_ready,       ///< .voteready
    ready,            ///< .ready
    commander_warp,   ///< .cmdwarp (host)
    vote_go,          ///< .votego
    force_go,         ///< .forcego
    units,            ///< .units (playback only)
    fake_watch,       ///< .fakewatch
    give,             ///< .give names...
    stop_give,        ///< .stopgive names...
    take,             ///< .take
    take_commander,   ///< .takecmd
    base_file,        ///< .base file (host)
    do_base,          ///< .dobase
    base_off,         ///< .baseoff
    record,           ///< .record name
    share_camera,     ///< .sharemappos
    share_sight,      ///< .sharelos
    f1_off,           ///< .f1off
    force_cd,         ///< .forcecd
    random_map,       ///< .randmap
    random_map_ex,    ///< .randmapex
    integrity_report, ///< .exereport, .tdreport, .tpreport, .gp3report, .crcreport
};

/// One command read from a chat line.
struct RecorderCommandLine {
    RecorderCommand command{RecorderCommand::none};
    int32_t first{};        ///< the first number argument, 0 when absent
    int32_t second{};       ///< the second number argument, 0 when absent
    uint8_t integrity_op{}; ///< for integrity_report, the private-channel op (3..7) it asks for
    char argument[32]{};    ///< the first word after the command, as typed
    char arguments[64]{};   ///< everything after the command word, as typed
};

/// Reads a recorder command out of a chat line.
///
/// The line is either the command itself or a chat line "<Name> .cmd args";
/// the command word is matched without case.
///
/// @param line the line; null reads as empty
/// @return the command, or RecorderCommand::none
[[nodiscard]] RecorderCommandLine parse_recorder_command(const char* line) noexcept;

/// Tells whether a command's words name a player.
///
/// The words are those after the command word, split at spaces; a word
/// names the player when it equals the name, matched without case.
///
/// @param line the command
/// @param name the player's name; need not end in a NUL
/// @param length the name's length in characters
/// @return true when one of the words is the name
[[nodiscard]] bool recorder_arguments_name(
    const RecorderCommandLine& line, const char* name, std::size_t length
) noexcept;

/// Returns everything after the command word as one player's name, which may
/// hold spaces and stand between double quotes.
///
/// @param line the command, which holds the text returned
/// @return the name, without the spaces and quotes around it; empty for none
[[nodiscard]] std::string_view recorder_arguments_as_name(const RecorderCommandLine& line) noexcept;

/// How well a typed name fits a player's.
enum class RecorderNameMatch : uint8_t {
    none,
    start, ///< it is how the player's name begins
    whole, ///< it is the player's name
};

/// Compares a typed name with a player's, without case.
///
/// @param typed the typed name
/// @param name the player's name; need not end in a NUL
/// @param length the name's length in characters
/// @return none for an empty name on either side or another player's
[[nodiscard]] RecorderNameMatch
recorder_name_match(std::string_view typed, const char* name, std::size_t length) noexcept;

/// Tells whether only the host's command has an effect.
///
/// .dobase is not one: any player asks for its base, and only the host's
/// machine builds it.
///
/// @param command the command
/// @return true for the speed lock, autopause, commander warp, .base, .baseoff and the map commands
[[nodiscard]] bool recorder_command_host_only(RecorderCommand command) noexcept;

/// Tells whether the command belongs to the opt-in session commands, which
/// network.recorder-session-commands makes available.
///
/// @param command the command
/// @return true for .autopause, .voteready, .ready, .forcego, .votego, .fakewatch, .forcecd, .f1off,
///         .randmap and .randmapex
[[nodiscard]] bool recorder_session_command(RecorderCommand command) noexcept;

/// Tells whether a command is the speed lock's (.syncon or .syncoff), which
/// only WireRules::speed_lock makes available.
///
/// @param command the command
/// @return true for speed_lock and speed_unlock
[[nodiscard]] bool recorder_speed_command(RecorderCommand command) noexcept;

} // namespace oa::netgame
