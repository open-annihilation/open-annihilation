// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Network launch settings shared with the battle room.
#pragma once

#include "oa/kingdoms/ui/frontend/lobby.hpp"

#include <cstddef>
#include <cstdint>
#include <span>

namespace oa::kingdoms::netgame::lobby {

using ui::frontend::FrontendMissionSetup;

// A launch profile uses the frontend's service word for the connection type.
OA_ASSERT_OFFSET(FrontendMissionSetup, from_service, 0);
OA_ASSERT_OFFSET(FrontendMissionSetup, player_limit, 12);
OA_ASSERT_OFFSET(FrontendMissionSetup, player_name, 200);
OA_ASSERT_OFFSET(FrontendMissionSetup, lock_options, 296);
OA_ASSERT_OFFSET(FrontendMissionSetup, max_units, 300);
OA_ASSERT_OFFSET(FrontendMissionSetup, tournament, 328);
OA_ASSERT_OFFSET(FrontendMissionSetup, kingdom, 332);
OA_ASSERT_OFFSET(FrontendMissionSetup, team, 336);

/// Supplies the two file services used at network launch.
struct SettingsHooks {
    /// Owner of the file services.
    void* context{};
    /// Writes the running program's path and returns its byte count, excluding
    /// the terminator, or zero on failure. A missing call ends the game.
    size_t (*module_path)(void* context, std::span<char> buffer){};
    /// Reads the Kingdoms section at path into the cleared profile, including
    /// defaults for missing keys. The path is the sole input, with no object
    /// or result. A missing call ends the game.
    void (*read_profile)(void* context, const char* path, FrontendMissionSetup& profile){};
};

/// Loads a network profile and applies its player, unit, side and team limits.
///
/// @param[out] profile launch settings, cleared again if a file service throws
/// @param file profile path or bare filename relative to the program directory
/// @param hooks path lookup and profile reader
/// @return the status byte, normally one, or zero on a read exception
/// @quirk A bare name uses up to 260 bytes of the combined path. An explicit
///        path uses up to 280. At 280 bytes the status is the next byte of
///        the combined path, or zero for an explicit path.
[[nodiscard]] uint8_t net_load_and_clamp_settings(
    FrontendMissionSetup& profile, const char* file, const SettingsHooks& hooks
);

/// Loads the network profile and applies it when its status is nonzero.
///
/// @param[out] profile launch settings read from the file
/// @param[in,out] live settings kept on failure or replaced in full on success
/// @param[out] loaded status byte widened to a full word
/// @param file profile path or bare filename
/// @param hooks path lookup and profile reader
void net_apply_loaded_settings(
    FrontendMissionSetup& profile,
    FrontendMissionSetup& live,
    int32_t& loaded,
    const char* file,
    const SettingsHooks& hooks
);

/// Selects the live connection type and remembers types one through four.
///
/// @param[in,out] profile launch settings retaining the last recognised type
/// @param[in,out] live settings receiving the requested type even if unrecognised
/// @param type requested connection type
void core_set_game_type(FrontendMissionSetup& profile, FrontendMissionSetup& live, int32_t type);

} // namespace oa::kingdoms::netgame::lobby
