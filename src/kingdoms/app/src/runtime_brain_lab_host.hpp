// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What Brain Lab keeps over a Kingdoms run, for the files that answer it:
// runtime_brain_lab.cpp, which starts, steps and reloads its battles, and
// runtime_brain_lab_units.cpp, which reads its units and draws for it.
#pragma once

#include "match_setup.hpp"
#include "brain_lab_seats.hpp"
#include "oa/app/brain_lab_desk.hpp"

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace oa::kingdoms::app {

struct Runtime;

/// Brain Lab over a run.
struct BrainLabHost {
    /// Makes the lab over a run.
    ///
    /// @param run the run, which outlives it
    explicit BrainLabHost(Runtime& run);

    /// The match rules a whole-map view puts aside, and the sight under them.
    struct Sight {
        std::vector<uint16_t> words{}; ///< every seat's sight of the ground
        uint8_t los_on{};              ///< KingdomsMatchSettings::los_on
        uint8_t mapping_on{};          ///< KingdomsMatchSettings::mapping_on
        bool reveal{};                 ///< the radar shows every unit
    };

    Runtime& runtime;             ///< the run
    BrainLabSeating seating{};    ///< what a battle's brains are seated with
    oa::app::BrainLabDesk desk;   ///< the lab
    std::optional<Sight> aside{}; ///< put aside while the whole map shows between ticks
    int32_t viewed{-1};           ///< the seat whose view shows, or -1 for the whole map
    double last_frame{};          ///< when the clock last ran, in seconds; 0 before it does
    bool building{};              ///< a battle is being started
    uint32_t seed{};              ///< the seed of the battle on screen
    /// The names of the sides a seat may play, by side.
    std::vector<std::string> sides{};
};

/// Tells whether a lab battle is on screen, its match loaded.
///
/// @param runtime the run
[[nodiscard]] bool lab_battle_loaded(const Runtime& runtime);

/// Fills the hooks that read units, and that ask nothing else of the run.
///
/// @param[in,out] hooks the lab's hooks; their context is the host
void bind_brain_lab_units(oa::app::BrainLabHooks& hooks);

/// Draws what the brains asked for over the battlefield, and a ring around
/// the inspected unit (Setup::WatchedDrawing).
///
/// @param context the host
/// @param[in,out] state the match, whose frame is being drawn
void draw_brain_lab(void* context, Setup& state);

} // namespace oa::kingdoms::app
