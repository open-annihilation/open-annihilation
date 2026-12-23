// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The key layout a command line chooses for one run of Kingdoms.
#pragma once

#include "oa/formats/oakeys/manifest.hpp"

#include <optional>
#include <string>

namespace oa::kingdoms::app {

/// The key layout the command line chose for this run, in place of the stored
/// one and without the player's own changes.
struct RunKeys {
    bool reset{};        ///< `--keys-reset`: the built-in layout
    std::string asked{}; ///< what `--keys` named, or empty
    /// The layout of the file, folder or package `asked` names. None for the
    /// id of an installed one.
    std::optional<oa::formats::oakeys::Manifest> opened{};

    /// Tells whether the command line chose the layout.
    [[nodiscard]] bool chosen() const noexcept { return reset || !asked.empty(); }
};

} // namespace oa::kingdoms::app
