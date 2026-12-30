// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The process's one endpoint and what the command line asked of it. A game
// opens the endpoint as it starts and serves it at each stage of its frames.
// The endpoint outlives the game, so that its client stays connected while
// the program goes from one game to another.
#pragma once

#include "endpoint.hpp"
#include "endpoint_options.hpp"

#include <filesystem>

namespace oa::app::automation {

/// The endpoint of the process and its options.
struct Serving {
    EndpointOptions options{}; ///< what the command line asked
    Endpoint endpoint;         ///< the endpoint, listening once opened
};

/// Returns the process's endpoint.
///
/// @return the one endpoint, made on first use
[[nodiscard]] Serving& serving();

/// Opens the endpoint when the command line asked for it and it does not
/// listen yet. Its address and token go to --fark-file's file, else to
/// automation.json in the folder of the preferences file.
///
/// Throws std::runtime_error when it cannot be opened (Endpoint::open).
///
/// @param preferences_file the preferences file the run reads
void open_serving(const std::filesystem::path& preferences_file);

/// Tells whether the endpoint listens, for a game that then serves it.
///
/// @return true once it was opened
[[nodiscard]] bool serving_now();

} // namespace oa::app::automation
