// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The host form's command-line names, team choice and game password encoding.

#include "oa/kingdoms/ui/multiplayer.hpp"

#include "oa/base/bytes.hpp"
#include "oa/formats/tdf.hpp"
#include "oa/kingdoms/data/languages.hpp"

#include <algorithm>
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

void keep_one(bool& set, char* dest, std::size_t limit, std::string_view saved) {
    if (set || saved.empty())
        return;
    const auto count = std::min(saved.size(), limit);
    std::memcpy(dest, saved.data(), count);
    dest[count] = '\0';
    set = true;
}

std::string too_long(std::string_view text, std::size_t limit, std::string_view option) {
    if (text.size() <= limit)
        return {};
    std::string message(option);
    message.append(": is longer than ").append(std::to_string(limit)).append(" characters");
    return message;
}

} // namespace

std::string accept_host_texts(
    std::string_view player, std::string_view game, std::string_view password, HostCommand& command
) {
    if (auto message = too_long(player, host_player_limit, "--player-name"); !message.empty())
        return message;
    if (auto message = too_long(game, host_text_limit, "--game-name"); !message.empty())
        return message;
    if (auto message = too_long(password, host_text_limit, "--game-password"); !message.empty())
        return message;
    store_field(command.player_set, command.player, player);
    store_field(command.game_set, command.game, game);
    store_field(command.password_set, command.password, password);
    return {};
}

void keep_saved_host_texts(
    HostCommand& command, std::string_view player, std::string_view game, std::string_view password
) {
    keep_one(command.player_set, command.player, host_player_limit, player);
    keep_one(command.game_set, command.game, host_text_limit, game);
    keep_one(command.password_set, command.password, host_text_limit, password);
}

void bind_host_command(netgame::lobby::HostedNames& launch, HostCommand& command) noexcept {
    if (!command.player_set && !command.game_set && !command.password_set)
        return;
    launch.mode = 1;
    launch.player = command.player;
    launch.game = command.game;
    launch.password = command.password;
}

uint8_t next_team(uint8_t current) noexcept {
    return current < no_team ? static_cast<uint8_t>(current + 1) : uint8_t{0};
}

std::string recording_notice(std::string_view name) {
    using data::languages::pack_wording;
    if (name.empty())
        return pack_wording("The recording will be named after the date, time and map.");
    constexpr std::string_view mark = "{name}";
    std::string line = pack_wording("The recording will be named {name}.");
    if (const auto at = line.find(mark); at != line.npos)
        line.replace(at, mark.size(), name);
    return line;
}

uint32_t password_code(const char* text) noexcept {
    if (text == nullptr)
        return 0;
    const auto length = std::strlen(text);
    const uint32_t sum = oa::formats::tdf::buffer_hash(
        reinterpret_cast<const uint8_t*>(text), static_cast<int32_t>(length)
    );
    return (sum >> 17) ^ sum;
}

void apply_game_password(KingdomsPlayerInfo& info, std::string_view password) noexcept {
    if (password.empty()) {
        info.block_after_stored_text[0] = 0;
        info.block_after_stored_text[1] = 0;
        info.flags_hi = static_cast<uint8_t>(info.flags_hi & ~OA_KINGDOMS_INFO_HI_PASSWORD);
        return;
    }
    char limited[host_text_capacity]{};
    const auto count = std::min(password.size(), host_text_limit);
    std::memcpy(limited, password.data(), count);
    limited[count] = '\0';
    const auto word = static_cast<uint16_t>(password_code(limited));
    oa::base::bytes::store_le16(info.block_after_stored_text, word);
    info.flags_hi = static_cast<uint8_t>(info.flags_hi | OA_KINGDOMS_INFO_HI_PASSWORD);
}

} // namespace oa::kingdoms::ui::multiplayer
