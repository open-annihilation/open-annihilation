// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Per-game profile for the shared Rover lobby client. Holds only the
// parameters where Total Annihilation and Kingdoms differ: interface slot
// count and version floor, default yard master port, houses service name,
// default cluster limit and settings bag key names.
#pragma once

#include <stdint.h>

namespace oa::rover {

/// Settings bag key names consulted when a profile attaches with a settings bag.
struct SettingsKeys {
    const char* game_reg_base{};
    const char* yard_port{};
    const char* throttle_messages{};
    const char* message_delay{};
    const char* default_server_host[3]{};
    const char* default_cluster_prefix{};
    const char* default_domain_prefix{};
    const char* default_cluster_size_prefix{};
    const char* default_display_prefix{};
};

/// Game-specific parameters for the shared Rover lobby client.
struct GameProfile {
    int32_t slot_count{};                  ///< interface table slot count (82 or 83)
    int32_t interface_version{};           ///< slot 0 interface version (0x0e or 0x0f)
    int32_t minimum_build_stamp{};         ///< slot 0 minimum signed build stamp
    uint16_t default_yard_port{};          ///< default yard master TCP port (9110 or 9120)
    const char* houses_service_name{};     ///< service table slot 15 name
    int32_t default_cluster_limit{};       ///< max baked clusters copied into slot 1's settings bag
    const uint8_t* baked_master_servers{}; ///< fallback server.byd bytes baked into the build
    int32_t baked_master_servers_size{};
    bool has_attach_with_settings{}; ///< true when the profile exposes the 83-slot table
    bool has_metagame{};             ///< true when the game has houses and a war over their land
    bool has_sectors{};              ///< true when a login asks for its area's sector map
    SettingsKeys settings_keys{};
};

/// Returns the Total Annihilation 3.1c Rover profile (the default).
///
/// @return Total Annihilation profile
const GameProfile& totala_profile();

/// Returns the Kingdoms Rover profile (83 slots, port 9120, HousesManager, settings bag).
///
/// @return Kingdoms profile
const GameProfile& kingdoms_profile();

/// Selects the active Rover game profile.
///
/// Call while Rover is detached (or before attach). A null pointer selects totala_profile().
///
/// @param profile profile to copy as active, or null for Total Annihilation
void set_active_profile(const GameProfile* profile);

/// Returns the currently active Rover game profile.
///
/// @return active profile
const GameProfile& active_profile();

} // namespace oa::rover
