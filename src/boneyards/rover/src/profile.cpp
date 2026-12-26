// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Built-in game profiles for the shared Rover lobby client.

#include "oa/rover/profile.hpp"

#include "oa/rover/interface.h"
#include "protocol.h"

extern const uint8_t kRoverBakedMasterServers[];
extern const int32_t kRoverBakedMasterServersSize;

namespace oa::rover {
namespace {

constexpr int32_t kKingdomsDefaultClusterLimit = 2;

GameProfile make_totala_profile() {
    GameProfile profile{};
    profile.slot_count = OA_ROVER_SLOT_COUNT;
    profile.interface_version = OA_ROVER_INTERFACE_VERSION;
    profile.minimum_build_stamp = OA_ROVER_MINIMUM_BUILD_STAMP;
    profile.default_yard_port = kRoverYardMasterPort;
    profile.houses_service_name = "HouseManager";
    profile.default_cluster_limit = 0;
    profile.user_name_characters = 15;
    profile.baked_master_servers = kRoverBakedMasterServers;
    profile.baked_master_servers_size = kRoverBakedMasterServersSize;
    profile.has_attach_with_settings = false;
    profile.has_sectors = true;
    return profile;
}

GameProfile make_kingdoms_profile() {
    GameProfile profile{};
    profile.slot_count = OA_ROVER_KINGDOMS_SLOT_COUNT;
    profile.interface_version = OA_ROVER_KINGDOMS_INTERFACE_VERSION;
    profile.minimum_build_stamp = OA_ROVER_KINGDOMS_MINIMUM_BUILD_STAMP;
    profile.default_yard_port = OA_ROVER_KINGDOMS_YARD_MASTER_PORT;
    profile.houses_service_name = "HousesManager";
    profile.default_cluster_limit = kKingdomsDefaultClusterLimit;
    profile.user_name_characters = 16;
    profile.baked_master_servers = kRoverBakedMasterServers;
    profile.baked_master_servers_size = kRoverBakedMasterServersSize;
    profile.has_attach_with_settings = true;
    profile.settings_keys.game_reg_base = "GameRegBase";
    profile.settings_keys.yard_port = "YardPort";
    profile.settings_keys.throttle_messages = "ThrotleMessages";
    profile.settings_keys.message_delay = "MessageDelay";
    profile.settings_keys.default_server_host[0] = "DefaultServerHost1";
    profile.settings_keys.default_server_host[1] = "DefaultServerHost2";
    profile.settings_keys.default_server_host[2] = "DefaultServerHost3";
    profile.settings_keys.default_cluster_prefix = "HCDefaultCluster_";
    profile.settings_keys.default_domain_prefix = "HCDefaultDomain_";
    profile.settings_keys.default_cluster_size_prefix = "HCDefaultClusterSize_";
    profile.settings_keys.default_display_prefix = "HCDefaultDisplay_";
    return profile;
}

GameProfile& active_profile_storage() {
    static GameProfile profile = make_totala_profile();
    return profile;
}

} // namespace

const GameProfile& totala_profile() {
    static const GameProfile kProfile = make_totala_profile();
    return kProfile;
}

const GameProfile& kingdoms_profile() {
    static const GameProfile kProfile = make_kingdoms_profile();
    return kProfile;
}

void set_active_profile(const GameProfile* profile) {
    active_profile_storage() = profile != nullptr ? *profile : totala_profile();
}

const GameProfile& active_profile() {
    return active_profile_storage();
}

} // namespace oa::rover
