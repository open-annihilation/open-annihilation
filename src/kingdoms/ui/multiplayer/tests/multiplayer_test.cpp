// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Host-form names from the command line.

#include "oa/kingdoms/ui/multiplayer.hpp"

#include "oa/test/check.hpp"

#include <cstring>
#include <string>

namespace {

using oa::kingdoms::ui::multiplayer::HostCommand;
using oa::kingdoms::ui::multiplayer::accept_host_texts;
using oa::kingdoms::ui::multiplayer::bind_host_command;
using oa::kingdoms::ui::multiplayer::keep_saved_host_texts;

void host_names() {
    HostCommand command;
    const auto accepted = accept_host_texts(std::string(15, 'A'), "Isle", "pw", command);
    OA_CHECK(accepted.empty());
    OA_CHECK(command.player_set && command.game_set && command.password_set);
    OA_CHECK(std::string(command.player) == std::string(15, 'A'));
    OA_CHECK(std::string(command.game) == "Isle");
    OA_CHECK(std::string(command.password) == "pw");

    HostCommand refused;
    const auto message = accept_host_texts(std::string(16, 'B'), "Isle", "pw", refused);
    OA_CHECK(message == "--player-name: is longer than 15 characters");
    OA_CHECK(!refused.player_set && !refused.game_set && !refused.password_set);

    HostCommand password;
    const auto hidden = accept_host_texts("Ada", "Isle", std::string(16, 'x'), password);
    OA_CHECK(hidden == "--game-password: is longer than 15 characters");
    OA_CHECK(hidden.find('x') == std::string::npos);
    OA_CHECK(!password.password_set);

    HostCommand game;
    const auto long_game = accept_host_texts("Ada", std::string(16, 'G'), "pw", game);
    OA_CHECK(long_game == "--game-name: is longer than 15 characters");
    OA_CHECK(long_game.find('G') == std::string::npos);
    OA_CHECK(!game.game_set);

    HostCommand blank;
    OA_CHECK(accept_host_texts("", "", "", blank).empty());
    OA_CHECK(!blank.player_set && !blank.game_set && !blank.password_set);

    // A field that already holds characters must end at the accepted name.
    HostCommand dirty;
    std::memset(dirty.player, 'Z', sizeof dirty.player);
    OA_CHECK(accept_host_texts("Ada", "", "", dirty).empty());
    OA_CHECK(dirty.player_set);
    OA_CHECK(std::memcmp(dirty.player, "Ada", 4) == 0);
    OA_CHECK(dirty.player[3] == '\0');
    OA_CHECK(dirty.player[4] == 'Z');
}

void saved_names() {
    HostCommand command;
    OA_CHECK(accept_host_texts("", "Isle", "", command).empty());
    keep_saved_host_texts(command, "Ada", "SavedGame", "secret");
    OA_CHECK(command.player_set && command.game_set && command.password_set);
    OA_CHECK(std::string(command.player) == "Ada");
    OA_CHECK(std::string(command.game) == "Isle");
    OA_CHECK(std::string(command.password) == "secret");

    oa::kingdoms::netgame::lobby::HostedNames launch{};
    bind_host_command(launch, command);
    OA_CHECK(launch.mode == 1);
    OA_CHECK(launch.player == command.player);
    OA_CHECK(launch.game == command.game);
    OA_CHECK(launch.password == command.password);
    OA_CHECK(std::string(launch.player) == "Ada");
    OA_CHECK(std::string(launch.game) == "Isle");
    OA_CHECK(std::string(launch.password) == "secret");

    oa::kingdoms::netgame::lobby::HostedNames existing{1, "Ada", "Isle", "pw"};
    HostCommand untouched;
    bind_host_command(existing, untouched);
    OA_CHECK(existing.mode == 1);
    OA_CHECK(std::string(existing.player) == "Ada");
    OA_CHECK(std::string(existing.game) == "Isle");
    OA_CHECK(std::string(existing.password) == "pw");

    const std::string fifteen(15, 'G');
    HostCommand kept;
    keep_saved_host_texts(kept, "", fifteen, "");
    OA_CHECK(kept.game_set);
    OA_CHECK(kept.game[14] == 'G');
    OA_CHECK(kept.game[15] == '\0');

    HostCommand edge;
    const std::string sixteen = fifteen + 'H';
    keep_saved_host_texts(edge, "", sixteen, "");
    OA_CHECK(edge.game[14] == 'G');
    OA_CHECK(edge.game[15] == '\0');
    OA_CHECK(edge.game_set);
}

} // namespace

int main() {
    host_names();
    saved_names();
    return oa::test::check_exit_status();
}
