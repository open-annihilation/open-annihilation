// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Match command storage, shared by startup, key input and typed commands.
#pragma once

#include "oa/kingdoms/ui/console/commands.hpp"
#include "oa/kingdoms/ui/console/labels.hpp"
#include "oa/kingdoms/ui/console/unit_commands.hpp"

#include <array>

namespace oa::kingdoms::ui::console {

/// The three match lists have 49, 10 and 55 names. The page shortcut
/// shares a handler, leaving the final handler slot free for the fallback.
inline constexpr size_t match_command_count = 49 + 10 + 55;

/// Owns the two catalogues and the sorted rows for a session. Unit input
/// takes the first 44 names and 43 handlers. The table refers into this
/// object, which must stay at a fixed address for the life of the match.
struct MatchCommands {
    std::array<const char*, unit_command_count + match_command_count + profile_names.size()>
        names{};
    std::array<CommandHandler, unit_handler_count + match_command_count + profile_names.size()>
        handlers{};
    std::array<CommandBinding, unit_command_count + match_command_count + profile_names.size()>
        rows{};
    CommandContext state;

    /// Prepares the unit catalogue before the match reads its keys.
    /// @param[in,out] session live game, outgoing records and traffic counters
    explicit MatchCommands(netgame::records::RecordSession& session);

    /// Keeps the table bound to its owning match.
    MatchCommands(const MatchCommands&) = delete;
    /// Keeps the table bound to its owning match.
    MatchCommands& operator=(const MatchCommands&) = delete;
};

/// Registers the computer player's directives before opening the profile file.
/// @param[in,out] commands command owner retained through match startup
void register_profile_commands(MatchCommands& commands);

/// Resets traffic counters at the current simulation tick, registers the
/// three match lists after the unit commands and installs the fallback.
/// @param[in,out] commands live match command table and delivery session
void core_register_startup_hooks(MatchCommands& commands);

} // namespace oa::kingdoms::ui::console
