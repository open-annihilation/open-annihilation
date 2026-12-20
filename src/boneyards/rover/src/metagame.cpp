// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The metagame slots (73, 74, 79, 80, 81) and the metagame handler (45).
// The Kingdoms game enters the metagame with five callbacks, queues service
// commands with their extra fields, and registers handlers for commands the
// service sends back. The Total Annihilation game never calls these slots,
// so they report false under its profile.

#include "slots.h"

#include "bags.h"
#include "handlers.h"
#include "lobby.h"
#include "oa/rover/profile.hpp"
#include "oa/rover/wire_text.h"
#include "record.h"
#include "requests.h"
#include "state.h"

#include <span>
#include <string.h>

namespace {

constexpr char kCommandEnterMetagame[] = "enter_metagame";
constexpr char kCommandLeaveMetagame[] = "leave_metagame";
constexpr char kCommandEnterConf[] = "metagame_enter_conf";
constexpr char kCommandLeaveConf[] = "metagame_leave_conf";
constexpr char kCommandTerrAllegiance[] = "terr_allegiance";
constexpr char kCommandTerrActivity[] = "terr_activity";
constexpr char kCommandTerrCrests[] = "terr_crests";
constexpr char kCommandMetaEvent[] = "meta_event";
constexpr char kKeyResult[] = "result";
constexpr char kKeyAllegiances[] = "allegiances";
constexpr char kKeyInfo[] = "info";
constexpr char kKeyCrests[] = "crests";
constexpr char kKeyStartId[] = "start_id";
constexpr char kKeyType[] = "type";

/// True under the Kingdoms profile, the only one whose game calls these slots.
bool kingdoms_game() {
    return oa::rover::active_profile().has_attach_with_settings;
}

/// Finds the service a destination text names, or null when it names none.
const RoverService* find_service(const char* destination) {
    static const RoverService kServices[] = {
        RoverService::Dispatcher,
        RoverService::CommManager,
        RoverService::Administrator,
        RoverService::Rover,
        RoverService::ChatManager,
        RoverService::UserManager,
        RoverService::GameManager,
        RoverService::YardMonitor,
        RoverService::YardMaster,
        RoverService::Guarddog,
        RoverService::WarManager,
        RoverService::ExtensionDll,
        RoverService::Retriever,
        RoverService::GuarddogProxy,
        RoverService::Crusades,
        RoverService::HouseManager,
    };
    if (destination == nullptr)
        return nullptr;
    for (const RoverService& service : kServices) {
        const char* name = rover_service_name(service);
        if (name == nullptr)
            continue;
        if (strcmp(name, destination) == 0)
            return &service;
    }
    return nullptr;
}

/// The text of an entry's field, or empty when the entry holds none.
const char* entry_text(const RoverEntry& entry, const char* key) {
    const RoverField* field = rover_entry_find(entry, key);
    const char* text = field != nullptr ? rover_field_text(*field) : nullptr;
    return text != nullptr ? text : "";
}

/// Queues one Crusades entry carrying no fields of its own.
bool send_simple_command(const char* command) {
    RoverRecord* record = nullptr;
    RoverEntry* entry = rover_add_request(&record, RoverService::Crusades, command);
    if (entry == nullptr) {
        rover_record_destroy(&record);
        return false;
    }
    rover_send_to_boneyard(record);
    return true;
}

} // namespace

bool ROVER_CALL rover_enter_metagame(
    RoverMetagameEnterConfFn enter_conf,
    RoverAllegianceFn allegiance,
    RoverTerritoryActivityFn activity,
    RoverTerritoryCrestsFn crests,
    RoverMetaEventFn event
) {
    if (!kingdoms_game())
        return false;
    if (!g_rover_state)
        return false;
    RoverHandlerSet& handlers = g_rover_state->handlers;
    handlers.metagame_enter_conf = enter_conf;
    handlers.metagame_allegiance = allegiance;
    handlers.metagame_activity = activity;
    handlers.metagame_crests = crests;
    handlers.metagame_event = event;
    rover_handler_arm(handlers, RoverHandlerId::Metagame);
    return send_simple_command(kCommandEnterMetagame);
}

bool ROVER_CALL rover_leave_metagame(RoverMetagameLeaveConfFn left) {
    if (!kingdoms_game())
        return false;
    if (!g_rover_state)
        return false;
    RoverHandlerSet& handlers = g_rover_state->handlers;
    handlers.metagame_left = left;
    rover_handler_arm(handlers, RoverHandlerId::Metagame);
    return send_simple_command(kCommandLeaveMetagame);
}

bool ROVER_CALL
rover_queue_command(const char* destination, const char* command, void* extra_fields) {
    if (!kingdoms_game())
        return false;
    if (!g_rover_state)
        return false;
    if (command == nullptr)
        return false;
    if (command[0] == '\0')
        return false;
    const RoverService* service = find_service(destination);
    if (service == nullptr)
        return false;
    RoverRecord* record = nullptr;
    RoverEntry* entry = rover_add_request(&record, *service, command);
    if (entry == nullptr) {
        rover_record_destroy(&record);
        return false;
    }
    if (extra_fields != nullptr)
        rover_walk_record_fields(static_cast<const RoverPropertyBag*>(extra_fields), *entry);
    rover_send_to_boneyard(record);
    return true;
}

bool ROVER_CALL rover_register_command_handler(const char* command, RoverCommandHandlerFn handler) {
    if (!kingdoms_game())
        return false;
    if (!g_rover_state)
        return false;
    if (command == nullptr)
        return false;
    if (command[0] == '\0' || handler == nullptr)
        return false;
    RoverHandlerSet& handlers = g_rover_state->handlers;
    for (RoverRegisteredCommand& slot : std::span{handlers.registered}.first(
             static_cast<std::size_t>(handlers.registered_count)
         )) {
        if (strcmp(slot.command, command) == 0) {
            slot.handler = handler;
            rover_handler_arm(handlers, RoverHandlerId::Metagame);
            return true;
        }
    }
    if (handlers.registered_count >= kRoverRegisteredCommandLimit)
        return false;
    RoverRegisteredCommand& slot = handlers.registered[handlers.registered_count++];
    rover_copy_bounded(slot.command, command, static_cast<int32_t>(sizeof slot.command));
    slot.handler = handler;
    rover_handler_arm(handlers, RoverHandlerId::Metagame);
    return true;
}

bool ROVER_CALL rover_unregister_command(const char* command) {
    if (!kingdoms_game())
        return false;
    if (!g_rover_state)
        return false;
    if (command == nullptr)
        return false;
    RoverHandlerSet& handlers = g_rover_state->handlers;
    for (RoverRegisteredCommand& slot : std::span{handlers.registered}.first(
             static_cast<std::size_t>(handlers.registered_count)
         )) {
        if (strcmp(slot.command, command) == 0) {
            slot = handlers.registered[--handlers.registered_count];
            handlers.registered[handlers.registered_count] = RoverRegisteredCommand{};
            return true;
        }
    }
    return false;
}

bool rover_accept_metagame(
    RoverHandlerSet& handlers, const RoverField& command, const RoverEntry& entry
) {
    const char* name = rover_field_text(command);
    if (name == nullptr)
        return false;
    if (strcmp(name, kCommandEnterConf) == 0) {
        if (handlers.metagame_enter_conf != nullptr) {
            int32_t result = 0;
            rover_entry_get_int(entry, kKeyResult, &result, 0);
            RoverPropertyBag* bag =
                rover_collect_field_bag(entry, nullptr, 0, RoverBagCommand::Kept);
            handlers.metagame_enter_conf(result, bag);
            rover_release_field_bag(bag);
        }
        return true;
    }
    if (strcmp(name, kCommandLeaveConf) == 0) {
        if (handlers.metagame_left != nullptr) {
            int32_t result = 0;
            rover_entry_get_int(entry, kKeyResult, &result, 0);
            handlers.metagame_left(result);
        }
        rover_handler_disarm(handlers, RoverHandlerId::Metagame);
        handlers.metagame_enter_conf = nullptr;
        handlers.metagame_allegiance = nullptr;
        handlers.metagame_activity = nullptr;
        handlers.metagame_crests = nullptr;
        handlers.metagame_event = nullptr;
        handlers.metagame_left = nullptr;
        return true;
    }
    if (strcmp(name, kCommandTerrAllegiance) == 0) {
        if (handlers.metagame_allegiance != nullptr)
            handlers.metagame_allegiance(entry_text(entry, kKeyAllegiances));
        return true;
    }
    if (strcmp(name, kCommandTerrActivity) == 0) {
        if (handlers.metagame_activity != nullptr) {
            // The activity is bytes, not text: give them back as they were sent.
            const char* info = entry_text(entry, kKeyInfo);
            char bytes[kRoverRecordTextLimit + 1];
            rover_encode_wire_text(
                bytes, sizeof bytes, info, static_cast<int32_t>(strlen(info)), -1, nullptr
            );
            handlers.metagame_activity(bytes);
        }
        return true;
    }
    if (strcmp(name, kCommandTerrCrests) == 0) {
        if (handlers.metagame_crests != nullptr) {
            uint32_t start_id = 0;
            rover_entry_get_uint(entry, kKeyStartId, &start_id, 0);
            handlers.metagame_crests(start_id, entry_text(entry, kKeyCrests));
        }
        return true;
    }
    if (strcmp(name, kCommandMetaEvent) == 0) {
        if (handlers.metagame_event != nullptr) {
            RoverPropertyBag* bag =
                rover_collect_field_bag(entry, nullptr, 0, RoverBagCommand::Kept);
            handlers.metagame_event(entry_text(entry, kKeyType), bag);
            rover_release_field_bag(bag);
        }
        return true;
    }
    for (const RoverRegisteredCommand& slot : std::span{handlers.registered}.first(
             static_cast<std::size_t>(handlers.registered_count)
         )) {
        if (strcmp(slot.command, name) == 0) {
            RoverPropertyBag* bag =
                rover_collect_field_bag(entry, nullptr, 0, RoverBagCommand::Kept);
            slot.handler(name, bag);
            rover_release_field_bag(bag);
            return true;
        }
    }
    return false;
}
