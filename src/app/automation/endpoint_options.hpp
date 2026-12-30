// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What the command line asked of the automation endpoint and of the status
// lines.
#pragma once

#include "listen_address.hpp"

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

namespace oa::app::automation {

/// The name of the file the endpoint's address and token are written to when
/// --fark-file names none, in the folder of the preferences file.
inline constexpr std::string_view default_endpoint_file_name = "automation.json";

/// When --quit-after-game ends the run.
enum class QuitAfter : uint8_t {
    none,  ///< --quit-after-game was not given
    game,  ///< once the game has ended
    score, ///< once the player leaves the score screen
};

/// What the command line asked of the endpoint.
struct EndpointOptions {
    bool enabled{};                                   ///< --fark was given
    std::optional<std::string> address;               ///< --fark-address as given
    std::optional<std::filesystem::path> file;        ///< --fark-file as given
    ListenAddress listen{};                           ///< the address check_options read
    bool status_stdout{};                             ///< --status-stdout was given
    std::optional<std::filesystem::path> status_file; ///< --status-file as given
    QuitAfter quit_after{QuitAfter::none};            ///< --quit-after-game
    /// --status-stdout was on the command line, so a launch file does not
    /// replace standard output.
    bool status_stdout_on_command{};
    /// --status-file was on the command line, so a launch file does not
    /// replace the file.
    bool status_file_on_command{};
    /// --quit-after-game was on the command line, so a launch file does not
    /// replace when the run leaves.
    bool quit_after_on_command{};
};

} // namespace oa::app::automation
