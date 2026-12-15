// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/netgame/lobby/settings.hpp"

#include "oa/kingdoms/netgame/lobby/battle_room.hpp"

#include <algorithm>
#include <array>
#include <cstring>
#include <string>
#include <string_view>

namespace oa::kingdoms::netgame::lobby {
namespace {

constexpr size_t module_path_limit = 260;
constexpr size_t profile_path_limit = 280;
constexpr int32_t first_connection = 1;
constexpr int32_t last_connection = 4;
constexpr int32_t min_players = 2;
constexpr int32_t max_players = 6;
constexpr int32_t min_units = 20;
constexpr int32_t max_units = 500;
constexpr int32_t no_selection = 0;
constexpr int32_t last_kingdom = 4;
constexpr int32_t last_team = 5;
constexpr int32_t options_locked = 1;

} // namespace

void net_apply_loaded_settings(
    FrontendMissionSetup& profile,
    FrontendMissionSetup& live,
    int32_t& loaded,
    const char* file,
    const SettingsHooks& hooks
) {
    loaded = net_load_and_clamp_settings(profile, file, hooks);
    if (loaded != 0)
        live = profile;
}

uint8_t net_load_and_clamp_settings(
    FrontendMissionSetup& profile, const char* file, const SettingsHooks& hooks
) {
    profile = {};
    try {
        uint8_t status = 1;
        std::string path;
        if (!std::strpbrk(file, "\\/:")) {
            if (!hooks.module_path)
                not_implemented("module_path");
            std::array<char, module_path_limit> buffer{};
            const size_t length = hooks.module_path(hooks.context, buffer);
            const std::string_view module(buffer.data(), std::min(length, buffer.size()));
            const auto slash = module.find_last_of("/\\");
            if (slash != std::string_view::npos)
                path.assign(module.substr(0, slash + 1));
            else if (!module.empty() && *file)
                ++file; // A nonempty program name without a directory drops the first letter.
            const size_t remaining = profile_path_limit - path.size();
            const size_t name_length = std::strlen(file);
            if (name_length >= remaining)
                status = static_cast<uint8_t>(file[remaining]);
            path.append(file, std::min(name_length, module_path_limit - path.size()));
        } else {
            path.assign(file, std::min(std::strlen(file), profile_path_limit));
            if (path.size() == profile_path_limit)
                status = 0;
        }

        if (!hooks.read_profile)
            not_implemented("read_profile");
        hooks.read_profile(hooks.context, path.c_str(), profile);
        if (profile.player_name[0] != '\0')
            profile.from_service = first_connection;
        if (profile.player_limit > max_players)
            profile.player_limit = max_players;
        else if (profile.player_limit < min_players)
            profile.player_limit = 0;

        const int32_t units = profile.max_units;
        if (units != 0)
            profile.max_units = std::clamp(units, min_units, max_units);
        if (profile.kingdom < no_selection || profile.kingdom > last_kingdom)
            profile.kingdom = no_selection;
        if (profile.team < no_selection || profile.team > last_team)
            profile.team = no_selection;
        if (profile.tournament != 0)
            profile.lock_options = options_locked;
        return status;
    } catch (...) {
        profile = {};
        return 0;
    }
}

void core_set_game_type(FrontendMissionSetup& profile, FrontendMissionSetup& live, int32_t type) {
    if (type >= first_connection && type <= last_connection)
        profile.from_service = type;
    live.from_service = type;
}

} // namespace oa::kingdoms::netgame::lobby
