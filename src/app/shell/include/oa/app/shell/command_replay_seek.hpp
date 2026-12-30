// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// One jump a recording was asked to make. The command line reads it before a
// game starts, and the game's start reads it from there.
#pragma once

#include <cstdint>

namespace oa::app {

/// One jump `--replay-seek FROM:TO` named.
struct CommandReplaySeek {
    uint32_t from{}; ///< the tick that arms it
    uint32_t to{};   ///< the tick to land on
};

} // namespace oa::app
