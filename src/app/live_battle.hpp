// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The live picture behind the shell's table (oa/app/shell/live_picture.hpp),
// for a game whose battle Runtime does not run.
#pragma once

#include "oa/app/shell/live_picture.hpp"

#include <cstdint>
#include <memory>

namespace oa::app {

/// What the machine and the command line ask of the pictures.
struct LiveMachine {
    bool fail_check{};        ///< have the device's self-check fail
    bool light{};             ///< a light machine, whose pictures lay no sun shadow
    uint32_t draw_threads{1}; ///< threads a picture is made on, this one among them
};

/// Owns the picture a table draws. It outlives every use of the table.
class LiveBattle {
  public:

    /// Makes one that has drawn nothing and holds no device.
    ///
    /// @param machine what the machine and the command line ask
    explicit LiveBattle(const LiveMachine& machine);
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
