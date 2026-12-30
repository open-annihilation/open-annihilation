// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Drives the installed game's menus with players' names of the test's own.
#pragma once

#include "lan.hpp"
#include "menu_play.hpp"

#include "oa/test/check.hpp"
#include "oa/test/scratch_directory.hpp"

#include <filesystem>
#include <string_view>
#include <system_error>

namespace oa::kingdoms::app {

/// The menus with players' names of their own, so a run leaves none in the game's folder.
struct OwnNamesPlay : MenuPlay {
    std::filesystem::path players;

    /// @param folder what the scratch folder of the names is called
    /// @param room whether the test puts a network room together, as a scripted match has it
    explicit OwnNamesPlay(std::string_view folder, bool room)
        : players(oa::test::make_scratch_directory(folder)) {
        run.profiles = players;
        if (room)
            run.match_ticks = 1;
        OA_CHECK(hooks.create(&run));
        bind_lan(run);
    }

    OwnNamesPlay(const OwnNamesPlay&) = delete;
    OwnNamesPlay& operator=(const OwnNamesPlay&) = delete;

    /// Removes the test's names.
    ~OwnNamesPlay() {
        std::error_code ignored;
        std::filesystem::remove_all(players, ignored);
    }

    /// Gives the menus one event.
    void send(const MenuEvent& event) {
        run.cinema.input.push_back(event);
        OA_CHECK(hooks.receive_input(&run));
    }
};

} // namespace oa::kingdoms::app
