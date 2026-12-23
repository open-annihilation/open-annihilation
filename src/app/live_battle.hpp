// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The live picture behind the shell's table (oa/app/shell/live_picture.hpp),
// for a game whose battle Runtime does not run.
#pragma once

#include "oa/app/shell/live_picture.hpp"

#include <memory>

namespace oa::app {

/// Owns the picture a table draws. It outlives every use of the table.
class LiveBattle {
  public:

    /// Makes one that has drawn nothing and holds no device.
    ///
    /// @param fail_check have the device's self-check fail
    explicit LiveBattle(bool fail_check);
    LiveBattle(const LiveBattle&) = delete;
    LiveBattle& operator=(const LiveBattle&) = delete;

    /// Lets go of the pictures and the device.
    ~LiveBattle();

    /// Returns the table a game draws through.
    ///
    /// @return the table, whose context is this object
    [[nodiscard]] LivePictureHooks hooks() noexcept;

  private:

    struct Parts;
    std::unique_ptr<Parts> parts_;
};

} // namespace oa::app
