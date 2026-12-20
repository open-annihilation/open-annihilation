// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Host-form names from the command line.

#include "oa/kingdoms/ui/multiplayer.hpp"

#include "oa/test/check.hpp"

#include <cstdint>
#include <cstring>
#include <string>

namespace {

using oa::kingdoms::ui::multiplayer::HostCommand;
using oa::kingdoms::ui::multiplayer::accept_host_texts;
using oa::kingdoms::ui::multiplayer::apply_game_password;
using oa::kingdoms::ui::multiplayer::bind_host_command;
using oa::kingdoms::ui::multiplayer::keep_saved_host_texts;
using oa::kingdoms::ui::multiplayer::next_team;
using oa::kingdoms::ui::multiplayer::password_code;

// Reference cases, generated: set nprtxmhzmr, 7 cases. Do not edit by hand.
enum PasswordCodeBuffer : int8_t { password_code_text };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PasswordCodeRef {
    int8_t buffer{};
    int64_t offset{};
};

struct PasswordCodeCase {
    const char* name{};
    PasswordCodeRef input{};
    uint32_t result{};
};

inline constexpr PasswordCodeCase password_code_cases[] = {
    {"empty", {password_code_text, 0}, 0u},
    {"secret", {password_code_text, 0}, 360389691u},
    {"wrong", {password_code_text, 0}, 1864848574u},
    {"Cloud", {password_code_text, 0}, 1341355534u},
    {"single_a", {password_code_text, 0}, 1633767889u},
    {"fifteen_chars", {password_code_text, 0}, 1777816583u},
    {"punctuation", {password_code_text, 0}, 656355992u},
};
// End of reference cases nprtxmhzmr.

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

void password_and_team() {
    constexpr const char* inputs[] = {
        "", "secret", "wrong", "Cloud", "a", "0123456789abcde", "Z9!@#"
    };
    static_assert(std::size(inputs) == std::size(password_code_cases));
    for (std::size_t index = 0; index < std::size(password_code_cases); ++index) {
        const auto& c = password_code_cases[index];
        OA_CHECK(c.input.buffer == password_code_text && c.input.offset == 0);
        OA_CHECK(password_code(inputs[index]) == c.result);
    }
    OA_CHECK(password_code(nullptr) == 0u);

    oa::kingdoms::KingdomsPlayerInfo info{};
    info.flags_hi = 0x08;
    apply_game_password(info, "secret");
    OA_CHECK(info.block_after_stored_text[0] == 0x3b);
    OA_CHECK(info.block_after_stored_text[1] == 0x1c);
    OA_CHECK(info.flags_hi == 0x0c);

    // Clearing the password removes the stored word and the password bit, keeping other bits.
    apply_game_password(info, "");
    OA_CHECK(info.block_after_stored_text[0] == 0x00);
    OA_CHECK(info.block_after_stored_text[1] == 0x00);
    OA_CHECK(info.flags_hi == 0x08);

    // A password past 15 characters keeps its first 15.
    apply_game_password(info, "0123456789abcdef");
    OA_CHECK(info.block_after_stored_text[0] == 0x07);
    OA_CHECK(info.block_after_stored_text[1] == 0x54);
    OA_CHECK(info.flags_hi == 0x0c);

    OA_CHECK(next_team(0) == 1);
    OA_CHECK(next_team(1) == 2);
    OA_CHECK(next_team(2) == 3);
    OA_CHECK(next_team(3) == 4);
    OA_CHECK(next_team(4) == 0);
    OA_CHECK(next_team(5) == 0);
}

} // namespace

int main() {
    host_names();
    saved_names();
    password_and_team();
    return oa::test::check_exit_status();
}
