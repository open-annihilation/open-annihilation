// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The Rover interface table and the slots that have no home of their own yet.
// Each stub reports failure (false, null or the invalid marker), so
// a host sees a lobby that is unavailable rather than one that half works.
// The game never uses slots 67, 68 or 73-81, so they and the handlers they
// arm (43 and 45-49) are left out. Slots 65 and 66, the locators,
// live with the pages and slot 69, room creation, with the rooms.

#include "slots.h"

#include "oa/rover/profile.hpp"

int32_t ROVER_CALL rover_check_version(int32_t iface_version, int32_t build_stamp) {
    const oa::rover::GameProfile& profile = oa::rover::active_profile();
    if (iface_version == profile.interface_version && build_stamp >= profile.minimum_build_stamp)
        return 1;
    return 0;
}

void ROVER_CALL rover_start_http_login(
    const char*, const char*, const char*, const char*, const char*, RoverHttpLoginFn
) {
}

void ROVER_CALL rover_request_areas(uint32_t, uint32_t, RoverOpaqueFn) {
}

bool ROVER_CALL rover_enter_metagame(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t) {
    return false;
}

bool ROVER_CALL rover_leave_metagame(uint32_t) {
    return false;
}

bool ROVER_CALL rover_get_house_info(uint32_t, uint32_t, uint32_t, uint32_t, const char*, void*) {
    return false;
}

bool ROVER_CALL rover_find_house(uint32_t, const char*, void*) {
    return false;
}

bool ROVER_CALL rover_set_house_info(uint32_t, uint32_t, void*) {
    return false;
}

bool ROVER_CALL rover_create_house(uint32_t, const char*, uint32_t, void*) {
    return false;
}

bool ROVER_CALL rover_queue_command(const char*, const char*, void*) {
    return false;
}

bool ROVER_CALL rover_register_command_handler(const char*, RoverOpaqueFn) {
    return false;
}

bool ROVER_CALL rover_unregister_command(const char*) {
    return false;
}

#define OA_ROVER_INIT_SLOT(ret, name, params) .name = rover_##name,
#define OA_ROVER_INIT_KG_ROOM_SLOT(ret, name, params) .name = rover_kingdoms_##name,
#define OA_ROVER_SKIP_SLOT(ret, name, params)

/// Holds the 82-slot Total Annihilation interface table in slot order, constant-initialised instead
/// of being filled on process attach; its contents never change.
static const RoverInterface kRoverInterface = {OA_ROVER_INTERFACE_SLOTS(
    OA_ROVER_INIT_SLOT, OA_ROVER_SKIP_SLOT, OA_ROVER_INIT_SLOT, RoverRoomInfoFn
)};

/// Holds the 83-slot Kingdoms interface table in slot order, inserting attach_with_settings at slot
/// 2 and binding the 8-argument room_info handlers on slots 11 and 12.
static const RoverKingdomsInterface kRoverKingdomsInterface = {OA_ROVER_INTERFACE_SLOTS(
    OA_ROVER_INIT_SLOT, OA_ROVER_INIT_SLOT, OA_ROVER_INIT_KG_ROOM_SLOT, RoverKingdomsRoomInfoFn
)};

#undef OA_ROVER_INIT_SLOT
#undef OA_ROVER_INIT_KG_ROOM_SLOT
#undef OA_ROVER_SKIP_SLOT

void ROVER_CALL rover_get_interface(const RoverInterface** out) {
    *out = &kRoverInterface;
}

void ROVER_CALL rover_kingdoms_get_interface(const RoverKingdomsInterface** out) {
    const oa::rover::GameProfile& profile = oa::rover::active_profile();
    if (profile.slot_count == OA_ROVER_KINGDOMS_SLOT_COUNT && profile.has_attach_with_settings)
        *out = &kRoverKingdomsInterface;
    else
        *out = nullptr;
}
