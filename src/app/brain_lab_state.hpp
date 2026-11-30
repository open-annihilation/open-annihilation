// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What Brain Lab keeps between frames, shared by the match
// (runtime_brain_lab.cpp) and its setup screen (runtime_brain_lab_screen.cpp).
#pragma once

#include "oa/app/brain_lab.hpp"
#include "oa/app/runtime.hpp"
#include "oa/ui/brain_picker/model.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>

namespace oa::app {

/// A brain the picker handed back for a seat of the setup screen.
struct BrainLabPicked {
    /// The seat, from 0.
    std::size_t seat{};
    /// The brain, its level and its options; an empty brain is the built-in player.
    oa::ui::brain_picker::Choice choice{};
    /// The choice goes on every seat.
    bool every_seat{};
};

/// What Brain Lab keeps between frames.
struct Runtime::BrainLabState {
    /// The setup of the match running, or of the last one started or set up.
    BrainLabSetup setup{};
    /// True once `setup` holds one: the setup screen opens on it.
    bool has_setup{};
    /// A setup that starts once the main menu shows and stays: the command
    /// line's, or the one the setup screen's START asked for.
    std::optional<BrainLabSetup> due{};
    /// Frames in a row the main menu has shown while a setup is due.
    uint32_t menu_frames{};
    /// The match on screen is a Brain Lab match.
    bool running{};
    /// Its end has been reported.
    bool ended{};
    /// The command line's setup has been read.
    bool option_taken{};
    /// Why the command line's setup cannot be read, told once the main menu
    /// is free. Empty when there is nothing to tell.
    std::string refusal{};
    /// What the brain picker handed back, until the setup screen takes it.
    std::optional<BrainLabPicked> picked{};
};

} // namespace oa::app
