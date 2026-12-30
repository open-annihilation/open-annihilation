// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Kingdoms 83-slot Rover interface table: slot count, version handshake,
// slot 2 attach_with_settings (YardPort, multi-cluster defaults, MessageDelay
// throttling), and slot 11/12 8-argument room_info with extra fields.

#include "../src/handlers.h"
#include "../src/record.h"
#include "../src/servers.h"
#include "../src/state.h"
#include "oa/platform/files.hpp"
#include "oa/platform/system.hpp"
#include "oa/rover/interface.h"
#include "oa/rover/platform.h"
#include "oa/rover/profile.hpp"
#include "oa/rover/strings.h"
#include "oa/test/check.hpp"

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#if defined(_WIN32)
#include <direct.h>
#include <process.h>
#define make_directory(path) _mkdir(path)
#define change_directory(path) _chdir(path)
#define remove_directory(path) _rmdir(path)
#define process_id() _getpid()
#else
#include <sys/stat.h>
#include <unistd.h>
#define make_directory(path) mkdir(path, 0755)
#define change_directory(path) chdir(path)
#define remove_directory(path) rmdir(path)
#define process_id() getpid()
#endif

namespace {

constexpr int32_t kLocationCapacity = 8;
const char* g_locations[kLocationCapacity]{};
int32_t g_location_count = 0;

void ROVER_CALL remember_location(const char* location) {
    if (g_location_count < kLocationCapacity)
        g_locations[g_location_count] = location;
    ++g_location_count;
}

int32_t enumerate_kingdoms(const RoverKingdomsInterface* table) {
    g_location_count = 0;
    table->enumerate_areas(remember_location);
    return g_location_count;
}

void set_bag_str(
    const RoverKingdomsInterface* table, RoverPropertyBag* bag, const char* key, const char* value
) {
    RoverString k{};
    RoverString v{};
    rover_string_assign_text(&k, key, static_cast<uint32_t>(strlen(key)));
    rover_string_assign_text(&v, value, static_cast<uint32_t>(strlen(value)));
    OA_CHECK(table->set_bag_string(bag, &k, &v));
    rover_string_release(&v);
    rover_string_release(&k);
}

void set_bag_int(
    const RoverKingdomsInterface* table, RoverPropertyBag* bag, const char* key, int32_t value
) {
    RoverString k{};
    rover_string_assign_text(&k, key, static_cast<uint32_t>(strlen(key)));
    OA_CHECK(table->set_field_int(bag, &k, value));
    rover_string_release(&k);
}

void set_bag_uint(
    const RoverKingdomsInterface* table, RoverPropertyBag* bag, const char* key, uint32_t value
) {
    RoverString k{};
    rover_string_assign_text(&k, key, static_cast<uint32_t>(strlen(key)));
    OA_CHECK(table->set_field_uint(bag, &k, value));
    rover_string_release(&k);
}

bool get_bag_uint(
    const RoverKingdomsInterface* table, RoverPropertyBag* bag, const char* key, uint32_t* out
) {
    RoverString k{};
    rover_string_assign_text(&k, key, static_cast<uint32_t>(strlen(key)));
    bool ok = table->get_field_uint(bag, &k, out);
    rover_string_release(&k);
    return ok;
}

bool get_bag_str(
    const RoverKingdomsInterface* table,
    RoverPropertyBag* bag,
    const char* key,
    char* out,
    size_t capacity
) {
    RoverString k{};
    RoverString v{};
    rover_string_assign_text(&k, key, static_cast<uint32_t>(strlen(key)));
    bool ok = table->get_field_string(bag, &k, &v);
    if (ok)
        snprintf(out, capacity, "%s", rover_string_text(&v));
    rover_string_release(&v);
    rover_string_release(&k);
    return ok;
}

void deliver_record(const RoverKingdomsInterface* table, const char* text) {
    RoverRecord* pending = nullptr;
    RoverRecord* record = nullptr;
    int32_t consumed = 0;
    RoverRecordStatus status = rover_record_receive(
        &pending, text, static_cast<int32_t>(strlen(text)), &consumed, &record
    );
    OA_CHECK(status == RoverRecordStatus::Ok);
    if (status != RoverRecordStatus::Ok) {
        rover_record_destroy(&pending);
        return;
    }
    rover_queue_push(g_rover_state->inbound, record);
    table->pump_events();
}

int g_room_info_calls = 0;
int32_t g_room_change = -1;
int32_t g_room_user_id = 0;
char g_room_username[32]{};
int32_t g_room_latency = 0;
int32_t g_room_icon = 0;
int32_t g_room_rank = 0;
char g_room_allegiance[32]{};
int32_t g_extra_house_id = -1;
uint32_t g_extra_crest = 0;
char g_extra_house_name[32]{};
int32_t g_extra_entry_count = 0;

void ROVER_CALL on_kingdoms_room_info(
    int32_t change,
    int32_t user_id,
    const char* username,
    int32_t latency,
    int32_t icon,
    int32_t rank,
    const char* allegiance,
    RoverPropertyBag* extra_fields
) {
    ++g_room_info_calls;
    g_room_change = change;
    g_room_user_id = user_id;
    snprintf(g_room_username, sizeof g_room_username, "%s", username ? username : "");
    g_room_latency = latency;
    g_room_icon = icon;
    g_room_rank = rank;
    snprintf(g_room_allegiance, sizeof g_room_allegiance, "%s", allegiance ? allegiance : "");
    g_extra_house_id = -1;
    g_extra_crest = 0;
    g_extra_house_name[0] = '\0';
    g_extra_entry_count = 0;
    const RoverKingdomsInterface* table = nullptr;
    rover_kingdoms_get_interface(&table);
    if (!table || !extra_fields)
        return;
    for (RoverBagEntry* e = table->get_first_bag_entry(extra_fields); e;
         e = table->get_next_bag_entry(extra_fields)) {
        ++g_extra_entry_count;
    }
    RoverString k{};
    rover_string_assign_text(&k, "house_id", 8);
    (void)table->get_field_int(extra_fields, &k, &g_extra_house_id);
    rover_string_release(&k);
    (void)get_bag_uint(table, extra_fields, "crest", &g_extra_crest);
    (void)get_bag_str(
        table, extra_fields, "house_name", g_extra_house_name, sizeof g_extra_house_name
    );
}

int g_entered_calls = 0;
int32_t g_entered_result = -1;
int g_ta_room_info_calls = 0;

void ROVER_CALL on_room_entered(int32_t result) {
    ++g_entered_calls;
    g_entered_result = result;
}

void ROVER_CALL
on_ta_room_info(int32_t, int32_t, const char*, int32_t, int32_t, int32_t, const char*) {
    ++g_ta_room_info_calls;
}

bool fail_net_startup() {
    return false;
}

void write_text_file(const char* path, const char* text) {
    FILE* file = oa::platform::open_file(path, "wb");
    OA_CHECK(file != nullptr);
    if (file) {
        fputs(text, file);
        fclose(file);
    }
}

uint32_t g_fake_clock_ms = 1000;

uint32_t fake_clock_ms() {
    return g_fake_clock_ms;
}

void check_slot_count_and_profile_gate() {
    // Default active profile before any set_active_profile call is Total Annihilation.
    const oa::rover::GameProfile& initial = oa::rover::active_profile();
    OA_CHECK(initial.slot_count == 82 && !initial.has_attach_with_settings);
    OA_CHECK(initial.interface_version == 0xe && initial.minimum_build_stamp == 19991103);
    OA_CHECK(initial.default_yard_port == 9110);
    OA_CHECK(initial.baked_master_servers != nullptr && initial.baked_master_servers_size > 0);

    OA_CHECK(
        sizeof(RoverKingdomsInterface) == 83u * sizeof(void (*)(void)) &&
        sizeof(RoverInterface) == 82u * sizeof(void (*)(void))
    );
    const oa::rover::GameProfile& ta = oa::rover::totala_profile();
    const oa::rover::GameProfile& kg = oa::rover::kingdoms_profile();
    OA_CHECK(ta.slot_count == 82 && !ta.has_attach_with_settings);
    OA_CHECK(ta.interface_version == 0xe && ta.minimum_build_stamp == 19991103);
    OA_CHECK(ta.default_cluster_limit == 0);
    OA_CHECK(
        ta.houses_service_name != nullptr && strcmp(ta.houses_service_name, "HouseManager") == 0
    );
    OA_CHECK(ta.baked_master_servers != nullptr && ta.baked_master_servers_size > 0);
    OA_CHECK(kg.slot_count == 83 && kg.has_attach_with_settings);
    OA_CHECK(kg.default_cluster_limit == 2);
    OA_CHECK(
        kg.baked_master_servers == ta.baked_master_servers &&
        kg.baked_master_servers_size == ta.baked_master_servers_size
    );
    OA_CHECK(
        kg.settings_keys.game_reg_base != nullptr &&
        strcmp(kg.settings_keys.game_reg_base, "GameRegBase") == 0
    );
    OA_CHECK(
        kg.settings_keys.default_server_host[0] != nullptr &&
        strcmp(kg.settings_keys.default_server_host[0], "DefaultServerHost1") == 0 &&
        kg.settings_keys.default_server_host[1] != nullptr &&
        strcmp(kg.settings_keys.default_server_host[1], "DefaultServerHost2") == 0 &&
        kg.settings_keys.default_server_host[2] != nullptr &&
        strcmp(kg.settings_keys.default_server_host[2], "DefaultServerHost3") == 0
    );

    // Under TA's profile, the 83-slot table is not exposed and slot 2 refuses to attach.
    oa::rover::set_active_profile(&ta);
    const RoverKingdomsInterface* table = nullptr;
    rover_kingdoms_get_interface(&table);
    OA_CHECK(table == nullptr);

    // Under Kingdoms' profile, the 83-slot table is exposed.
    oa::rover::set_active_profile(&kg);
    rover_kingdoms_get_interface(&table);
    OA_CHECK(table != nullptr);
    OA_CHECK(table->attach_with_settings != nullptr);
    OA_CHECK(table->unregister_command != nullptr);

    // Flipping slot_count or has_attach_with_settings to TA's value disables the 83-slot table.
    oa::rover::GameProfile mutated = kg;
    mutated.slot_count = ta.slot_count;
    oa::rover::set_active_profile(&mutated);
    const RoverKingdomsInterface* mutated_table = nullptr;
    rover_kingdoms_get_interface(&mutated_table);
    OA_CHECK(mutated_table == nullptr);

    mutated = kg;
    mutated.has_attach_with_settings = ta.has_attach_with_settings;
    oa::rover::set_active_profile(&mutated);
    rover_kingdoms_get_interface(&mutated_table);
    OA_CHECK(mutated_table == nullptr);
    OA_CHECK(!table->attach_with_settings(9120, nullptr));

    oa::rover::set_active_profile(&kg);
}

void check_version_truth_table(const RoverKingdomsInterface* table) {
    struct Case {
        uint32_t iface_version;
        uint32_t build_stamp;
        int32_t expected;
    };

    const Case cases[] = {
        {0xf, 200001031u, 1},
        {0xf, 200001030u, 0},
        {0xf, 19991103u, 0},
        {0xe, 200001031u, 0},
        {0xf, 0x7fffffffu, 1},
        {0xf, 0x80000000u, 0},
        {0xf, 0xffffffffu, 0},
    };
    for (const Case& c : cases) {
        int32_t result = table->check_version(
            static_cast<int32_t>(c.iface_version), static_cast<int32_t>(c.build_stamp)
        );
        OA_CHECK(result == c.expected);
    }

    // Setting interface_version or minimum_build_stamp to TA's value fails the Kingdoms handshake.
    oa::rover::GameProfile bad_ver = oa::rover::kingdoms_profile();
    bad_ver.interface_version = oa::rover::totala_profile().interface_version;
    oa::rover::set_active_profile(&bad_ver);
    OA_CHECK(table->check_version(0xf, 200001031) == 0);

    oa::rover::GameProfile bad_stamp = oa::rover::kingdoms_profile();
    bad_stamp.minimum_build_stamp = oa::rover::totala_profile().minimum_build_stamp;
    oa::rover::set_active_profile(&bad_stamp);
    OA_CHECK(table->check_version(0xf, 200001030) == 1);

    oa::rover::set_active_profile(&oa::rover::kingdoms_profile());
}

void check_attach_with_settings_slot(const RoverKingdomsInterface* table) {
    // Pumping while detached does nothing and does not crash.
    table->pump_events();

    // Failed net_startup refuses both attach_with_settings and slot 1 attach.
    {
        const RoverPlatform* native = rover_native_platform();
        RoverPlatform failing = *native;
        failing.net_startup = fail_net_startup;
        rover_use_platform(&failing);
        OA_CHECK(!table->attach_with_settings(9120, nullptr));
        OA_CHECK(!table->attach());
        rover_use_platform(nullptr);
    }

    // Slot 2 (attach_with_settings): supply a custom port and clusters via bag.
    // The baked list holds one entry with region "US East" and one with no region.
    // Cluster 1 shares name "alpha" with a different domain (no region); cluster 2 has a different
    // name on the same domain (no region); cluster 3 matches both (gets "US East"); cluster 4
    // matches the regionless baked entry (no region).
    static const char kCustomBaked[] =
        "alpha\tclusters.coreprime.net\t2\tCorePrime (Alpha)\tD\tUS East\r\n"
        "noreg\texample.net\t3\tRegionless\t\r\n";
    oa::rover::GameProfile custom_baked = oa::rover::kingdoms_profile();
    custom_baked.baked_master_servers = reinterpret_cast<const uint8_t*>(kCustomBaked);
    custom_baked.baked_master_servers_size = static_cast<int32_t>(sizeof kCustomBaked - 1);
    oa::rover::set_active_profile(&custom_baked);

    RoverPropertyBag* bag = table->create_property_bag();
    OA_CHECK(bag != nullptr);
    set_bag_str(table, bag, "HCDefaultCluster_1", "alpha");
    set_bag_str(table, bag, "HCDefaultDomain_1", "other.example");
    set_bag_int(table, bag, "HCDefaultClusterSize_1", 2);
    set_bag_str(table, bag, "HCDefaultDisplay_1", "USA, West Coast");
    set_bag_str(table, bag, "HCDefaultCluster_2", "other");
    set_bag_str(table, bag, "HCDefaultDomain_2", "clusters.coreprime.net");
    set_bag_int(table, bag, "HCDefaultClusterSize_2", 3);
    set_bag_str(table, bag, "HCDefaultDisplay_2", "USA, East Coast");
    set_bag_str(table, bag, "HCDefaultCluster_3", "alpha");
    set_bag_str(table, bag, "HCDefaultDomain_3", "clusters.coreprime.net");
    set_bag_int(table, bag, "HCDefaultClusterSize_3", 2);
    set_bag_str(table, bag, "HCDefaultDisplay_3", "Matched Alpha");
    set_bag_str(table, bag, "HCDefaultCluster_4", "noreg");
    set_bag_str(table, bag, "HCDefaultDomain_4", "example.net");
    set_bag_int(table, bag, "HCDefaultClusterSize_4", 3);
    set_bag_str(table, bag, "HCDefaultDisplay_4", "Matched NoReg");

    OA_CHECK(table->attach_with_settings(9125, bag));
    oa::rover::set_active_profile(&oa::rover::kingdoms_profile());
    OA_CHECK(g_rover_state != nullptr && g_rover_state->settings == bag);
    uint32_t stored_port = 0;
    OA_CHECK(get_bag_uint(table, g_rover_state->settings, "YardPort", &stored_port));
    OA_CHECK(stored_port == 9125u);

    OA_CHECK(enumerate_kingdoms(table) == 4);
    OA_CHECK(strcmp(g_locations[0], "USA, West Coast") == 0);
    OA_CHECK(strcmp(g_locations[1], "USA, East Coast") == 0);
    OA_CHECK(strcmp(g_locations[2], "Matched Alpha") == 0);
    OA_CHECK(strcmp(g_locations[3], "Matched NoReg") == 0);
    OA_CHECK(rover_server_region("USA, West Coast") == nullptr);
    OA_CHECK(rover_server_region("USA, East Coast") == nullptr);
    const char* matched_region = rover_server_region("Matched Alpha");
    OA_CHECK(matched_region != nullptr && strcmp(matched_region, "US East") == 0);
    OA_CHECK(rover_server_region("Matched NoReg") == nullptr);
    const char* selected = nullptr;
    table->find_current_area(&selected);
    OA_CHECK(selected != nullptr && strcmp(selected, "USA, West Coast") == 0);

    // Check slot 11/12 8-argument room_info callback with extra fields in a property bag,
    // including a 1-character username and an ignored empty username.
    g_room_info_calls = 0;
    OA_CHECK(
        table->enter_room(7, 1, nullptr, on_room_entered, on_kingdoms_room_info, nullptr, nullptr)
    );
    deliver_record(
        table,
        "{[Rover<S:command=room_info><U:area_id=1><U:room_id=7><U:user_id=2a>"
        "<S:username=AramonKnight><I:latency=2><I:icon=4><I:rank=9><S:allegiance=Aramon>"
        "<I:house_id=55><U:crest=12><S:house_name=IronCrown>]}"
    );
    OA_CHECK(g_room_info_calls == 1);
    OA_CHECK(g_room_change == 0 && g_room_user_id == 0x2a);
    OA_CHECK(strcmp(g_room_username, "AramonKnight") == 0);
    OA_CHECK(g_room_latency == 2 && g_room_icon == 4 && g_room_rank == 9);
    OA_CHECK(strcmp(g_room_allegiance, "Aramon") == 0);
    OA_CHECK(g_extra_house_id == 55 && g_extra_crest == 0x12u);
    OA_CHECK(strcmp(g_extra_house_name, "IronCrown") == 0);
    OA_CHECK(g_extra_entry_count == 4); // command + house_id + crest + house_name

    deliver_record(
        table,
        "{[Rover<S:command=room_info><U:area_id=1><U:room_id=7><U:user_id=2b>"
        "<S:username=A><I:latency=1><S:allegiance=Aramon>]}"
    );
    OA_CHECK(g_room_info_calls == 2 && strcmp(g_room_username, "A") == 0);
    deliver_record(
        table,
        "{[Rover<S:command=room_info><U:area_id=1><U:room_id=7><U:user_id=2c>"
        "<S:username=><I:latency=1><S:allegiance=Aramon>]}"
    );
    OA_CHECK(g_room_info_calls == 2);

    // Check slot 12 switch_room transfers the 8-argument room_info callback on entered_room,
    // and clears the entered_room handler's kingdoms_room_info afterward.
    g_entered_calls = 0;
    g_room_info_calls = 0;
    OA_CHECK(table->switch_room(
        8, 1, nullptr, 7, 1, on_room_entered, on_kingdoms_room_info, nullptr, nullptr
    ));
    deliver_record(
        table, "{[Rover<S:command=entered_room><U:area_id=1><U:room_id=8><I:result=0>]}"
    );
    OA_CHECK(g_entered_calls == 1 && g_entered_result == 0);
    OA_CHECK(g_rover_state->handlers.lobby.entered_room.kingdoms_room_info == nullptr);
    deliver_record(
        table,
        "{[Rover<S:command=room_info><U:area_id=1><U:room_id=8><U:user_id=3b>"
        "<S:username=TarosMage><I:latency=1><S:allegiance=Taros><I:house_id=77>]}"
    );
    OA_CHECK(g_room_info_calls == 1 && g_room_user_id == 0x3b && g_extra_house_id == 77);

    // A subsequent 7-argument TA switch_room clears any pending kingdoms_room_info.
    const RoverInterface* ta_table = nullptr;
    rover_get_interface(&ta_table);
    OA_CHECK(table->switch_room(
        9, 1, nullptr, 8, 1, on_room_entered, on_kingdoms_room_info, nullptr, nullptr
    ));
    OA_CHECK(g_rover_state->handlers.lobby.entered_room.kingdoms_room_info != nullptr);
    g_ta_room_info_calls = 0;
    OA_CHECK(ta_table->switch_room(
        9, 1, nullptr, 8, 1, on_room_entered, on_ta_room_info, nullptr, nullptr
    ));
    OA_CHECK(g_rover_state->handlers.lobby.entered_room.kingdoms_room_info == nullptr);
    deliver_record(
        table, "{[Rover<S:command=entered_room><U:area_id=1><U:room_id=9><I:result=0>]}"
    );
    deliver_record(
        table,
        "{[Rover<S:command=room_info><U:area_id=1><U:room_id=9><U:user_id=3c>"
        "<S:username=Veruna><I:latency=1><S:allegiance=Veruna>]}"
    );
    OA_CHECK(g_ta_room_info_calls == 1 && g_room_info_calls == 1);

    table->detach();
    OA_CHECK(g_rover_state == nullptr);

    // Slot 2 prefers serv_sav.byd, then server.byd, before default clusters.
    write_text_file("boneyards/server.byd", "ship\texample.net\t1\tShipped KG\tD\r\n");
    OA_CHECK(table->attach_with_settings(9120, nullptr));
    OA_CHECK(enumerate_kingdoms(table) == 1 && strcmp(g_locations[0], "Shipped KG") == 0);
    table->detach();

    write_text_file("boneyards/serv_sav.byd", "saved\texample.net\t1\tSaved KG\tD\r\n");
    OA_CHECK(table->attach_with_settings(9120, nullptr));
    OA_CHECK(enumerate_kingdoms(table) == 1 && strcmp(g_locations[0], "Saved KG") == 0);
    table->detach();
    remove("boneyards/serv_sav.byd");
    remove("boneyards/server.byd");

    // Slot 2 with a null bag creates an internal settings bag, stores YardPort, and falls back to
    // the baked master server list. Also verify rover_servers_add_default handles a null settings
    // pointer under Kingdoms' profile (all prefix keys non-null).
    OA_CHECK(table->attach_with_settings(9120, nullptr));
    OA_CHECK(g_rover_state != nullptr && g_rover_state->settings != nullptr);
    stored_port = 0;
    OA_CHECK(get_bag_uint(table, g_rover_state->settings, "YardPort", &stored_port));
    OA_CHECK(stored_port == 9120u);
    char unused_cluster[64]{};
    OA_CHECK(!get_bag_str(
        table, g_rover_state->settings, "HCDefaultCluster_1", unused_cluster, sizeof unused_cluster
    ));
    OA_CHECK(enumerate_kingdoms(table) == 1);
    OA_CHECK(strcmp(g_locations[0], "CorePrime (Alpha)") == 0);
    {
        RoverPropertyBag* saved_settings = g_rover_state->settings;
        g_rover_state->settings = nullptr;
        RoverServerList fallback_list{};
        rover_servers_add_default(fallback_list);
        OA_CHECK(
            fallback_list.count == 1 &&
            strcmp(fallback_list.entries[0].location, "CorePrime (Alpha)") == 0
        );
        rover_servers_clear(fallback_list);
        g_rover_state->settings = saved_settings;
    }
    table->detach();

    // An empty HCDefaultCluster_1 string stops the settings-bag loop and falls back to baked list.
    RoverPropertyBag* empty_cluster_bag = table->create_property_bag();
    set_bag_str(table, empty_cluster_bag, "HCDefaultCluster_1", "");
    set_bag_str(table, empty_cluster_bag, "HCDefaultDomain_1", "example.net");
    set_bag_int(table, empty_cluster_bag, "HCDefaultClusterSize_1", 2);
    set_bag_str(table, empty_cluster_bag, "HCDefaultDisplay_1", "ShouldSkip");
    OA_CHECK(table->attach_with_settings(9120, empty_cluster_bag));
    OA_CHECK(enumerate_kingdoms(table) == 1 && strcmp(g_locations[0], "CorePrime (Alpha)") == 0);
    table->detach();

    // A cluster entry with cluster_size < 1 stops the settings-bag loop and falls back.
    RoverPropertyBag* zero_size_bag = table->create_property_bag();
    set_bag_str(table, zero_size_bag, "HCDefaultCluster_1", "zero");
    set_bag_str(table, zero_size_bag, "HCDefaultDomain_1", "example.net");
    set_bag_int(table, zero_size_bag, "HCDefaultClusterSize_1", 0);
    set_bag_str(table, zero_size_bag, "HCDefaultDisplay_1", "ShouldSkipZero");
    OA_CHECK(table->attach_with_settings(9120, zero_size_bag));
    OA_CHECK(enumerate_kingdoms(table) == 1 && strcmp(g_locations[0], "CorePrime (Alpha)") == 0);
    table->detach();

    // Slot 1 fills up to default_cluster_limit (2) entries from the baked master list into the
    // settings bag, preserving their regions and ignoring a third baked entry.
    static const char kThreeBaked[] = "west\texample.org\t2\tWest Shard\tD\tUS West\r\n"
                                      "east\texample.org\t3\tEast Shard\t\tUS East\r\n"
                                      "extra\texample.org\t1\tThird Shard\t\tEU\r\n";
    oa::rover::GameProfile three_baked = oa::rover::kingdoms_profile();
    three_baked.baked_master_servers = reinterpret_cast<const uint8_t*>(kThreeBaked);
    three_baked.baked_master_servers_size = static_cast<int32_t>(sizeof kThreeBaked - 1);
    oa::rover::set_active_profile(&three_baked);
    OA_CHECK(table->attach());
    char text[64]{};
    OA_CHECK(
        get_bag_str(table, g_rover_state->settings, "HCDefaultCluster_1", text, sizeof text) &&
        strcmp(text, "west") == 0
    );
    OA_CHECK(
        get_bag_str(table, g_rover_state->settings, "HCDefaultCluster_2", text, sizeof text) &&
        strcmp(text, "east") == 0
    );
    OA_CHECK(!get_bag_str(table, g_rover_state->settings, "HCDefaultCluster_3", text, sizeof text));
    OA_CHECK(enumerate_kingdoms(table) == 2);
    OA_CHECK(
        strcmp(g_locations[0], "West Shard") == 0 && strcmp(g_locations[1], "East Shard") == 0
    );
    const char* west_region = rover_server_region("West Shard");
    const char* east_region = rover_server_region("East Shard");
    OA_CHECK(west_region != nullptr && strcmp(west_region, "US West") == 0);
    OA_CHECK(east_region != nullptr && strcmp(east_region, "US East") == 0);
    table->detach();

    // Missing domain/display prefix keys in the profile skip those keys safely and fall back.
    oa::rover::GameProfile null_prefixes = oa::rover::kingdoms_profile();
    null_prefixes.settings_keys.default_domain_prefix = nullptr;
    null_prefixes.settings_keys.default_display_prefix = nullptr;
    oa::rover::set_active_profile(&null_prefixes);
    OA_CHECK(table->attach());
    OA_CHECK(!get_bag_str(table, g_rover_state->settings, "HCDefaultDomain_1", text, sizeof text));
    OA_CHECK(!get_bag_str(table, g_rover_state->settings, "HCDefaultDisplay_1", text, sizeof text));
    OA_CHECK(enumerate_kingdoms(table) == 1 && strcmp(g_locations[0], "CorePrime (Alpha)") == 0);
    table->detach();

    // Missing cluster-prefix key in the profile skips settings-bag clusters and falls back.
    oa::rover::GameProfile no_cluster_key = oa::rover::kingdoms_profile();
    no_cluster_key.settings_keys.default_cluster_prefix = nullptr;
    oa::rover::set_active_profile(&no_cluster_key);
    RoverPropertyBag* skipped_bag = table->create_property_bag();
    set_bag_str(table, skipped_bag, "HCDefaultCluster_1", "ignored");
    set_bag_str(table, skipped_bag, "HCDefaultDomain_1", "ignored.net");
    set_bag_int(table, skipped_bag, "HCDefaultClusterSize_1", 1);
    set_bag_str(table, skipped_bag, "HCDefaultDisplay_1", "Ignored");
    OA_CHECK(table->attach_with_settings(9120, skipped_bag));
    OA_CHECK(enumerate_kingdoms(table) == 1 && strcmp(g_locations[0], "CorePrime (Alpha)") == 0);
    table->detach();

    // attach() caps numbered default clusters at 9 (digits '1'..'9').
    static const char kTenBaked[] = "c1\td.net\t1\tCluster 1\tD\r\n"
                                    "c2\td.net\t1\tCluster 2\t\r\n"
                                    "c3\td.net\t1\tCluster 3\t\r\n"
                                    "c4\td.net\t1\tCluster 4\t\r\n"
                                    "c5\td.net\t1\tCluster 5\t\r\n"
                                    "c6\td.net\t1\tCluster 6\t\r\n"
                                    "c7\td.net\t1\tCluster 7\t\r\n"
                                    "c8\td.net\t1\tCluster 8\t\r\n"
                                    "c9\td.net\t1\tCluster 9\t\r\n"
                                    "c10\td.net\t1\tCluster 10\t\r\n";
    oa::rover::GameProfile capped = oa::rover::kingdoms_profile();
    capped.baked_master_servers = reinterpret_cast<const uint8_t*>(kTenBaked);
    capped.baked_master_servers_size = static_cast<int32_t>(sizeof kTenBaked - 1);
    capped.default_cluster_limit = 10;
    oa::rover::set_active_profile(&capped);
    OA_CHECK(table->attach());
    OA_CHECK(
        get_bag_str(table, g_rover_state->settings, "HCDefaultCluster_9", text, sizeof text) &&
        strcmp(text, "c9") == 0
    );
    OA_CHECK(!get_bag_str(table, g_rover_state->settings, "HCDefaultCluster_:", text, sizeof text));
    OA_CHECK(g_rover_state->servers.count == 9);
    table->detach();
    oa::rover::set_active_profile(&oa::rover::kingdoms_profile());
}

void check_pump_message_delay(const RoverKingdomsInterface* table) {
    const RoverPlatform* native = rover_native_platform();
    RoverPlatform fake = *native;
    fake.clock_ms = fake_clock_ms;
    rover_use_platform(&fake);

    RoverPropertyBag* bag = table->create_property_bag();
    set_bag_int(table, bag, "ThrotleMessages", 1);
    set_bag_uint(table, bag, "MessageDelay", 50);
    OA_CHECK(table->attach_with_settings(9120, bag));

    g_room_info_calls = 0;
    OA_CHECK(
        table->enter_room(9, 1, nullptr, on_room_entered, on_kingdoms_room_info, nullptr, nullptr)
    );

    // Queue two records at once.
    const char* rec_text = "{[Rover<S:command=room_info><U:area_id=1><U:room_id=9><U:user_id=1>"
                           "<S:username=First><I:latency=1><S:allegiance=Zhon>]}";
    for (int i = 0; i < 2; ++i) {
        RoverRecord* pending = nullptr;
        RoverRecord* record = nullptr;
        int32_t consumed = 0;
        OA_CHECK(
            rover_record_receive(
                &pending, rec_text, static_cast<int32_t>(strlen(rec_text)), &consumed, &record
            ) == RoverRecordStatus::Ok
        );
        rover_queue_push(g_rover_state->inbound, record);
    }

    // At t=1000, first pump delivers only one record (throttled).
    g_fake_clock_ms = 1000;
    table->pump_events();
    OA_CHECK(g_room_info_calls == 1);

    // Within MessageDelay (50 ms), pump returns without delivering the second record.
    g_fake_clock_ms = 1050;
    table->pump_events();
    OA_CHECK(g_room_info_calls == 1);

    // Past MessageDelay (> 50 ms), the second record is delivered.
    g_fake_clock_ms = 1051;
    table->pump_events();
    OA_CHECK(g_room_info_calls == 2);

    table->detach();

    // A negative signed ThrotleMessages value does not throttle (both records drain in one pump).
    RoverPropertyBag* neg_bag = table->create_property_bag();
    set_bag_int(table, neg_bag, "ThrotleMessages", -1);
    set_bag_uint(table, neg_bag, "MessageDelay", 500);
    OA_CHECK(table->attach_with_settings(9120, neg_bag));
    g_room_info_calls = 0;
    OA_CHECK(
        table->enter_room(9, 1, nullptr, on_room_entered, on_kingdoms_room_info, nullptr, nullptr)
    );
    for (int i = 0; i < 2; ++i) {
        RoverRecord* pending = nullptr;
        RoverRecord* record = nullptr;
        int32_t consumed = 0;
        OA_CHECK(
            rover_record_receive(
                &pending, rec_text, static_cast<int32_t>(strlen(rec_text)), &consumed, &record
            ) == RoverRecordStatus::Ok
        );
        rover_queue_push(g_rover_state->inbound, record);
    }
    table->pump_events();
    OA_CHECK(g_room_info_calls == 2);
    table->detach();
    rover_use_platform(nullptr);
}

} // namespace

int g_enter_conf_calls = 0;
int32_t g_enter_result = -1;
int g_allegiance_calls = 0;
char g_allegiance_text[64]{};
int g_activity_calls = 0;
char g_activity_text[64]{};
int g_crests_calls = 0;
char g_crests_text[64]{};
uint32_t g_crests_start = 0xffffffffu;
int g_event_calls = 0;
char g_event_type[32]{};
int g_left_calls = 0;
int32_t g_left_result = -1;
int g_command_calls = 0;
char g_command_name[32]{};

void ROVER_CALL on_enter_conf(int32_t result, RoverPropertyBag*) {
    ++g_enter_conf_calls;
    g_enter_result = result;
}

void ROVER_CALL on_allegiance(const char* text) {
    ++g_allegiance_calls;
    snprintf(g_allegiance_text, sizeof g_allegiance_text, "%s", text ? text : "");
}

void ROVER_CALL on_activity(const char* text) {
    ++g_activity_calls;
    snprintf(g_activity_text, sizeof g_activity_text, "%s", text ? text : "");
}

void ROVER_CALL on_crests(uint32_t start_id, const char* text) {
    ++g_crests_calls;
    snprintf(g_crests_text, sizeof g_crests_text, "%s", text ? text : "");
    g_crests_start = start_id;
}

void ROVER_CALL on_event(const char* type, RoverPropertyBag*) {
    ++g_event_calls;
    snprintf(g_event_type, sizeof g_event_type, "%s", type ? type : "");
}

void ROVER_CALL on_left(int32_t result) {
    ++g_left_calls;
    g_left_result = result;
}

void ROVER_CALL on_command(const char* command, RoverPropertyBag*) {
    ++g_command_calls;
    snprintf(g_command_name, sizeof g_command_name, "%s", command ? command : "");
}

/// The metagame slots under both profiles, and handler 45's deliveries.
void check_metagame_slots(const RoverKingdomsInterface* table) {
    // Total Annihilation profile: every metagame slot refuses.
    oa::rover::set_active_profile(&oa::rover::totala_profile());
    OA_CHECK(
        !table->enter_metagame(on_enter_conf, on_allegiance, on_activity, on_crests, on_event)
    );
    OA_CHECK(!table->queue_command("Crusades", "terr_info_req", nullptr));
    OA_CHECK(!table->register_command_handler("terr_status", on_command));

    oa::rover::set_active_profile(&oa::rover::kingdoms_profile());
    OA_CHECK(table->attach());
    OA_CHECK(table->enter_metagame(on_enter_conf, on_allegiance, on_activity, on_crests, on_event));
    OA_CHECK(table->register_command_handler("terr_status", on_command));
    OA_CHECK(!table->register_command_handler("", on_command));
    OA_CHECK(!table->register_command_handler("no_handler", nullptr));
    // Sixteen handlers fit; a seventeenth distinct command does not.
    char name[32]{};
    for (int at = 0; at < 15; ++at) {
        snprintf(name, sizeof name, "extra_%d", at);
        OA_CHECK(table->register_command_handler(name, on_command));
    }
    OA_CHECK(!table->register_command_handler("extra_overflow", on_command));
    OA_CHECK(table->register_command_handler("terr_status", on_command));
    OA_CHECK(table->unregister_command("extra_14"));
    OA_CHECK(!table->unregister_command("extra_14"));
    OA_CHECK(table->register_command_handler("extra_overflow", on_command));

    // The queued territory request carries the service, command and fields.
    RoverPropertyBag* bag = table->create_property_bag();
    set_bag_uint(table, bag, "terr_id", 8199);
    RoverString type_key{};
    RoverString type_value{};
    rover_string_assign_text(&type_key, "type", 4);
    rover_string_assign_text(&type_value, "status", 6);
    table->set_bag_string(bag, &type_key, &type_value);
    rover_string_release(&type_value);
    rover_string_release(&type_key);
    OA_CHECK(table->queue_command("Crusades", "terr_info_req", bag));
    table->destroy_property_bag(bag);
    OA_CHECK(!table->queue_command("NoSuchService", "terr_info_req", nullptr));
    OA_CHECK(!table->queue_command("Crusades", "", nullptr));
    bool saw_request = false;
    for (RoverEventQueue& queue : g_rover_state->outbound) {
        while (RoverRecord* record = rover_queue_pop(queue)) {
            char text[1024]{};
            int32_t length = 0;
            if (rover_record_format(*record, text, sizeof text - 1, &length) ==
                RoverRecordStatus::Ok) {
                text[length] = '\0';
                if (strstr(text, "command=terr_info_req") != nullptr &&
                    strstr(text, "<U:terr_id=2007>") != nullptr &&
                    strstr(text, "type=status") != nullptr)
                    saw_request = true;
            }
            rover_record_destroy(&record);
        }
    }
    OA_CHECK(saw_request);

    deliver_record(table, "{[Rover<S:command=metagame_enter_conf><I:result=3>]}");
    OA_CHECK(g_enter_conf_calls == 1 && g_enter_result == 3);
    deliver_record(table, "{[Rover<S:command=terr_allegiance><S:allegiances=HTC>]}");
    OA_CHECK(g_allegiance_calls == 1 && strcmp(g_allegiance_text, "HTC") == 0);
    deliver_record(table, "{[Rover<S:command=terr_activity><S:info=a\x81\xe2\xff>]}");
    OA_CHECK(g_activity_calls == 1 && strcmp(g_activity_text, "a\x81\xe2\xff") == 0);
    deliver_record(table, "{[Rover<S:command=terr_crests><S:crests=ABCDEFGH><U:start_id=1a>]}");
    OA_CHECK(g_crests_calls == 1 && strcmp(g_crests_text, "ABCDEFGH") == 0);
    OA_CHECK(g_crests_start == 0x1a);
    deliver_record(table, "{[Rover<S:command=terr_crests><S:crests=ZZZZZZZZ>]}");
    OA_CHECK(g_crests_calls == 2 && g_crests_start == 0);
    OA_CHECK(!table->register_command_handler("", on_command));
    deliver_record(table, "{[Rover<S:command=meta_event><S:type=EOW_HONOR>]}");
    OA_CHECK(g_event_calls == 1 && strcmp(g_event_type, "EOW_HONOR") == 0);
    deliver_record(table, "{[Rover<S:command=terr_status><U:terr_id=2007>]}");
    OA_CHECK(g_command_calls == 1 && strcmp(g_command_name, "terr_status") == 0);

    // Asking to leave keeps the callbacks; the confirmation brings its result
    // and then drops them.
    OA_CHECK(table->leave_metagame(on_left));
    deliver_record(table, "{[Rover<S:command=terr_activity><S:info=cd>]}");
    OA_CHECK(g_activity_calls == 2 && g_left_calls == 0);
    deliver_record(table, "{[Rover<S:command=metagame_leave_conf><I:result=4>]}");
    OA_CHECK(g_left_calls == 1 && g_left_result == 4);
    deliver_record(table, "{[Rover<S:command=terr_activity><S:info=ef>]}");
    deliver_record(table, "{[Rover<S:command=terr_crests><S:crests=ZZZZZZZZ>]}");
    deliver_record(table, "{[Rover<S:command=metagame_leave_conf><I:result=5>]}");
    OA_CHECK(g_activity_calls == 2 && g_crests_calls == 2 && g_left_calls == 1);
    // Asking to leave alone is enough to hear the confirmation.
    OA_CHECK(table->leave_metagame(on_left));
    deliver_record(table, "{[Rover<S:command=metagame_leave_conf><I:result=6>]}");
    OA_CHECK(g_left_calls == 2 && g_left_result == 6);
    // Entering again without the entry or crests callbacks drops the old ones.
    OA_CHECK(table->enter_metagame(on_enter_conf, on_allegiance, on_activity, on_crests, on_event));
    OA_CHECK(table->enter_metagame(nullptr, on_allegiance, on_activity, nullptr, on_event));
    deliver_record(table, "{[Rover<S:command=metagame_enter_conf><I:result=9>]}");
    deliver_record(table, "{[Rover<S:command=terr_crests><S:crests=YYYYYYYY>]}");
    OA_CHECK(g_enter_conf_calls == 1 && g_crests_calls == 2);
    OA_CHECK(table->leave_metagame(nullptr));
    deliver_record(table, "{[Rover<S:command=metagame_leave_conf><I:result=0>]}");
    OA_CHECK(g_left_calls == 2);
    // Registering another command re-arms the handler, but the callbacks
    // dropped on leaving stay dropped.
    OA_CHECK(table->register_command_handler("terr_status", on_command));
    deliver_record(table, "{[Rover<S:command=terr_crests><S:crests=QQQQQQQQ>]}");
    OA_CHECK(g_crests_calls == 2);
    // An unregistered command is no longer delivered.
    OA_CHECK(table->unregister_command("terr_status"));
    deliver_record(table, "{[Rover<S:command=terr_status><U:terr_id=2007>]}");
    OA_CHECK(g_command_calls == 1);
    table->detach();
    // Detached, the Kingdoms slots refuse instead of touching state.
    OA_CHECK(
        !table->enter_metagame(on_enter_conf, on_allegiance, on_activity, on_crests, on_event)
    );
    OA_CHECK(!table->queue_command("Crusades", "terr_info_req", nullptr));
    OA_CHECK(!table->register_command_handler("terr_status", on_command));
    OA_CHECK(!table->unregister_command("terr_status"));
    OA_CHECK(!table->leave_metagame(on_left));
}

int main() {
    const auto temporary_value = oa::platform::environment_value("TMPDIR");
    const char* temporary = temporary_value ? temporary_value->c_str() : nullptr;
    char directory[512];
    // The address suffix keeps parallel copies of this test (which may
    // share a process id across containers) out of each other's folders.
    snprintf(
        directory,
        sizeof directory,
        "%s/rover-kingdoms-interface-test-%d-%llx",
        temporary && *temporary ? temporary : ".",
        static_cast<int>(process_id()),
        static_cast<unsigned long long>(reinterpret_cast<uintptr_t>(&g_crests_calls) & 0xfffffu)
    );
    make_directory(directory);
    OA_CHECK(change_directory(directory) == 0);
    make_directory("boneyards");

    check_slot_count_and_profile_gate();

    const RoverKingdomsInterface* table = nullptr;
    rover_kingdoms_get_interface(&table);
    OA_CHECK(table != nullptr);
    if (table != nullptr) {
        check_version_truth_table(table);
        check_attach_with_settings_slot(table);
        check_pump_message_delay(table);
        check_metagame_slots(table);
    }

    oa::rover::set_active_profile(nullptr);
    remove_directory("boneyards");
    if (change_directory("..") == 0)
        remove_directory(directory);
    return oa::test::check_exit_status();
}
