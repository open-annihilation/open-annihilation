// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The files a start carries, and the file types this copy opens: done once a
// process, whichever games it goes on to play.
#pragma once

#include "oa/app/package_install.hpp"
#include "oa/app/shell/start_options.hpp"

#include <memory>

namespace oa::app {

/// Whether a question on this display would have nobody to answer it.
///
/// @return true under CI and on a stand-in video driver
[[nodiscard]] bool unattended_display();

/// The instance lock, held until the process exits, and the files the
/// desktop gave the process.
struct OpenedFiles {
    std::unique_ptr<package_install::FileLock> instance_lock{};
    bool taken{}; ///< take() has run

    /// Takes the desktop's files once, even if the player later switches games:
    /// hands them to the copy already running, or posts them for the game that
    /// starts and makes this copy the opener of the player's file types.
    ///
    /// @param options the command line
    /// @return true if another process took the files
    bool take(const StartOptions& options);
};

} // namespace oa::app
