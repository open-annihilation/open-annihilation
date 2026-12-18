// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The host form's command-line names.

#include "oa/kingdoms/ui/multiplayer.hpp"

#include <cstring>
#include <string>

namespace oa::kingdoms::ui::multiplayer {
namespace {

void store_field(bool& set, char* dest, std::string_view text) {
    if (text.empty())
        return;
    std::memcpy(dest, text.data(), text.size());
    dest[text.size()] = '\0';
    set = true;
}

void keep_one(bool& set, char* dest, std::string_view saved) {
    if (set || saved.empty())
        return;
    const auto count = saved.size() < host_text_limit ? saved.size() : host_text_limit;
    std::memcpy(dest, saved.data(), count);
    dest[count] = '\0';
    set = true;
}

std::string too_long(std::string_view text, std::string_view option) {
    if (text.size() < host_text_capacity)
        return {};
    std::string message(option);
    message.append(": is longer than 15 characters");
    return message;
}

} // namespace

std::string accept_host_texts(
    std::string_view player, std::string_view game, std::string_view password, HostCommand& command
) {
    if (auto message = too_long(player, "--player-name"); !message.empty())
        return message;
    if (auto message = too_long(game, "--game-name"); !message.empty())
        return message;
    if (auto message = too_long(password, "--game-password"); !message.empty())
        return message;
    store_field(command.player_set, command.player, player);
    store_field(command.game_set, command.game, game);
    store_field(command.password_set, command.password, password);
    return {};
}

void keep_saved_host_texts(
    HostCommand& command, std::string_view player, std::string_view game, std::string_view password
) {
    keep_one(command.player_set, command.player, player);
    keep_one(command.game_set, command.game, game);
    keep_one(command.password_set, command.password, password);
}

void bind_host_command(netgame::lobby::HostedNames& launch, HostCommand& command) noexcept {
    if (!command.player_set && !command.game_set && !command.password_set)
        return;
    launch.mode = 1;
    launch.player = command.player;
    launch.game = command.game;
    launch.password = command.password;
}

} // namespace oa::kingdoms::ui::multiplayer
