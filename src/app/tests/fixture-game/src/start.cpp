// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/app/tests_fixture_game/start.hpp"

#include "session.hpp"

#include <array>
#include <iostream>
#include <string_view>

namespace oa::fixture_game {
namespace {

/// The command words the fixture takes. The program itself reads the
/// renderer's words and the data folder.
constexpr std::array<std::string_view, 9> honoured{
    "--game",
    "--skip-intro",
    "--mute",
    "--preferences-file",
    "--user-folder",
    "--data-dir",
    "--frames",
    "--snapshot",
    "--input-events",
};

} // namespace

int fixture_game_start(
    const oa::app::GameStartFacts& facts, oa::ui::game_switch::GameServices& services
) {
    const auto refused = oa::app::first_refused_word(facts.command_words, honoured);
    if (!refused.empty()) {
        std::cerr << "open-annihilation: the fixture cannot do what " << refused << " asks.\n";
        return 2;
    }
    Session session(facts, services);
    oa::app::GameSession run;
    if (run.start(session.hooks()))
        run.drive();
    if (session.problem().empty())
        return 0;
    std::cerr << "open-annihilation: " << session.problem() << '\n';
    return 1;
}

} // namespace oa::fixture_game
