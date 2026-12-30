// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Kingdoms login over the scripted in-memory server: verifies default yard
// master port 9120, HousesManager in outgoing record text, the Kingdoms
// cluster list (and baked master list), DefaultServerHost1..3 fallback, and
// rover_session_service(kingdoms_profile()). Each check fails when its
// profile field is switched to Total Annihilation's value.

#include "../src/requests.h"
#include "../src/servers.h"
#include "../src/state.h"
#include "oa/boneyards/rover_session.hpp"
#include "oa/platform/system.hpp"
#include "oa/rover/interface.h"
#include "oa/rover/platform.h"
#include "oa/rover/profile.hpp"
#include "oa/rover/strings.h"
#include "oa/test/check.hpp"
#include "scripted_server.hpp"

#include <atomic>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <string>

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

constexpr uint16_t kKingdomsYardPort = 9120;
constexpr uint16_t kKingdomsBoneyardPort = 9121;
constexpr uint32_t kUserId = 0x2a;
constexpr int32_t kLoginConfirmedStage = 8;
constexpr int kWaitLimitMs = 5000;
constexpr int kWaitSpinCap = 2000;

const RoverPlatform* g_native = nullptr;
RoverPlatform g_fake{};

std::atomic<bool> g_saw_houses_manager{false};
std::atomic<bool> g_saw_ta_house_manager{false};
std::atomic<bool> g_saw_logout{false};
std::atomic<int32_t> g_stage{0};
std::atomic<bool> g_login_failed{false};
std::atomic<int> g_logouts{0};

void answer(
    oa::rover::test::ScriptedRole role,
    oa::rover::test::ScriptedStream& stream,
    const char* record,
    void*
) {
    if (strstr(record, "[HousesManager<S:command=house_info_req>]"))
        g_saw_houses_manager = true;
    if (strstr(record, "[HouseManager<"))
        g_saw_ta_house_manager = true;
    if (role == oa::rover::test::ScriptedRole::YardMaster) {
        if (strstr(record, "<S:command=get_servers>")) {
            oa::rover::test::scripted_server_reply(
                stream,
                "{[Rover<S:command=server_list><S:cluster_name=alpha>"
                "<S:domain=clusters.coreprime.net><I:cluster_size=2>"
                "<S:name=CorePrime (Alpha)><I:last=1>]}"
            );
        } else if (strstr(record, "<S:command=connect>")) {
            oa::rover::test::scripted_server_reply(
                stream, "{[Rover<S:command=connect_to><S:ip=127.0.0.1><I:port=9121><I:result=0>]}"
            );
        }
        return;
    }
    if (strstr(record, "<S:command=connect_type>")) {
        oa::rover::test::scripted_server_reply(
            stream,
            "{[Rover<S:command=connect_info><S:seed=kingdoms><S:type=server>"
            "<S:compression=text>]}"
        );
    } else if (strstr(record, "<S:command=login>")) {
        oa::rover::test::scripted_server_reply(
            stream, "{[Rover<S:command=login_confirmed><U:user_id=2a><U:area_id=1><I:result=0>]}"
        );
    } else if (strstr(record, "<S:command=logout>")) {
        g_saw_logout = true;
        oa::rover::test::scripted_server_reply(stream, "{[Rover<S:command=logout_confirmed>]}");
    }
}

// Resolve alpha1.clusters.coreprime.net and fallback1.example to 127.0.0.1; fail others.
bool fake_lookup(const char* host, uint32_t* out_address) {
    if (!host || !out_address)
        return false;
    if (strcmp(host, "alpha1.clusters.coreprime.net") == 0 ||
        strcmp(host, "fallback2.example") == 0) {
        *out_address = 0x7f000001u;
        return true;
    }
    return g_native->ipv4_parse(host, out_address);
}

void ROVER_CALL on_progress(int32_t stage, int32_t result, int32_t, int32_t, const char*) {
    g_stage = stage;
    if (result != 0)
        g_login_failed = true;
}

void ROVER_CALL on_alert(int32_t, const char*, void*) {
}

void ROVER_CALL on_disconnect(int32_t, char, int32_t) {
    g_login_failed = true;
}

void ROVER_CALL on_logged_out() {
    ++g_logouts;
}

bool clock_ran_out(uint32_t start) {
    return g_native->clock_ms() - start >= static_cast<uint32_t>(kWaitLimitMs);
}

bool read_bag_str(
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

void reset_run_state() {
    oa::rover::test::scripted_server_reset_stats();
    g_saw_houses_manager = false;
    g_saw_ta_house_manager = false;
    g_saw_logout = false;
    g_stage = 0;
    g_login_failed = false;
    g_logouts = 0;
}

struct LoginRunResult {
    bool cluster_ok{};
    bool settings_ok{};
    bool login_ok{};
    bool houses_ok{};
    bool logout_ok{};
};

// Runs the core Kingdoms login over the scripted server under the supplied profile.
LoginRunResult run_kingdoms_login_once(const oa::rover::GameProfile& profile) {
    LoginRunResult out{};
    remove("boneyards/serv_sav.byd");
    remove("boneyards/server.byd");
    reset_run_state();
    oa::rover::set_active_profile(&profile);

    const RoverInterface* base = nullptr;
    rover_get_interface(&base);
    const RoverKingdomsInterface* kg_table = nullptr;
    rover_kingdoms_get_interface(&kg_table);

    if (!base->attach())
        return out;
    if (!g_rover_state) {
        base->detach();
        return out;
    }

    // Verify cluster list and settings bag populated by the Kingdoms profile.
    out.cluster_ok =
        g_rover_state->servers.count == 1 &&
        strcmp(g_rover_state->servers.entries[0].name, "alpha") == 0 &&
        strcmp(g_rover_state->servers.entries[0].domain, "clusters.coreprime.net") == 0 &&
        g_rover_state->servers.entries[0].cluster_size == 2 &&
        strcmp(g_rover_state->servers.entries[0].location, "CorePrime (Alpha)") == 0 &&
        g_rover_state->servers.entries[0].selected;
    const char* region = rover_server_region("CorePrime (Alpha)");
    out.cluster_ok = out.cluster_ok && region != nullptr && strcmp(region, "US East") == 0;

    if (kg_table && g_rover_state->settings) {
        char cluster1[64]{};
        char domain1[64]{};
        char display1[64]{};
        int32_t size1 = 0;
        uint32_t yard_port = 0;
        RoverString k_size{};
        rover_string_assign_text(&k_size, "HCDefaultClusterSize_1", 22);
        bool has_size = kg_table->get_field_int(g_rover_state->settings, &k_size, &size1);
        rover_string_release(&k_size);
        RoverString k_port{};
        rover_string_assign_text(&k_port, "YardPort", 8);
        bool has_port = kg_table->get_field_uint(g_rover_state->settings, &k_port, &yard_port);
        rover_string_release(&k_port);
        out.settings_ok =
            read_bag_str(
                kg_table, g_rover_state->settings, "HCDefaultCluster_1", cluster1, sizeof cluster1
            ) &&
            strcmp(cluster1, "alpha") == 0 &&
            read_bag_str(
                kg_table, g_rover_state->settings, "HCDefaultDomain_1", domain1, sizeof domain1
            ) &&
            strcmp(domain1, "clusters.coreprime.net") == 0 && has_size && size1 == 2 &&
            read_bag_str(
                kg_table, g_rover_state->settings, "HCDefaultDisplay_1", display1, sizeof display1
            ) &&
            strcmp(display1, "CorePrime (Alpha)") == 0 && has_port &&
            yard_port == kKingdomsYardPort;
    }

    if (base->activate()) {
        if (base->start_login(
                "CorePrime (Alpha)", "monarch", "secret", on_progress, on_alert, on_disconnect
            )) {
            const uint32_t start = g_native->clock_ms();
            for (int spins = 0; spins < kWaitSpinCap; ++spins) {
                base->pump_events();
                if (g_stage == kLoginConfirmedStage || g_login_failed || clock_ran_out(start))
                    break;
                g_native->sleep_ms(1);
            }
            out.login_ok =
                !g_login_failed && g_stage == kLoginConfirmedStage &&
                oa::rover::test::scripted_server_dialled_yard_port() == kKingdomsYardPort;
            if (out.login_ok) {
                // Queue a HousesManager request on the active boneyard link and verify wire text.
                RoverRecord* req = nullptr;
                RoverEntry* entry =
                    rover_add_request(&req, RoverService::HouseManager, "house_info_req");
                if (entry != nullptr && req != nullptr) {
                    rover_queue_push(
                        g_rover_state
                            ->outbound[static_cast<int32_t>(rover_active_boneyard(*g_rover_state))],
                        req
                    );
                }
                const uint32_t wait_houses = g_native->clock_ms();
                for (int spins = 0; spins < kWaitSpinCap; ++spins) {
                    if (g_saw_houses_manager || g_saw_ta_house_manager ||
                        clock_ran_out(wait_houses)) {
                        break;
                    }
                    g_native->sleep_ms(1);
                }
                out.houses_ok = g_saw_houses_manager && !g_saw_ta_house_manager;
                base->send_logout(static_cast<int32_t>(kUserId), on_logged_out);
                const uint32_t wait_logout = g_native->clock_ms();
                for (int spins = 0; spins < kWaitSpinCap; ++spins) {
                    base->pump_events();
                    if (g_logouts > 0 || clock_ran_out(wait_logout))
                        break;
                    g_native->sleep_ms(1);
                }
                out.logout_ok = g_saw_logout.load() && g_logouts.load() == 1;
            }
        }
        base->deactivate();
    }
    base->detach();
    remove("boneyards/serv_sav.byd");
    return out;
}

void check_default_server_host_fallback() {
    remove("boneyards/serv_sav.byd");
    remove("boneyards/server.byd");
    oa::rover::set_active_profile(&oa::rover::kingdoms_profile());
    const RoverKingdomsInterface* table = nullptr;
    rover_kingdoms_get_interface(&table);
    OA_CHECK(table != nullptr);
    if (!table)
        return;

    RoverPropertyBag* bag = table->create_property_bag();
    auto put_str = [&](const char* k, const char* v) {
        RoverString ks{};
        RoverString vs{};
        rover_string_assign_text(&ks, k, static_cast<uint32_t>(strlen(k)));
        rover_string_assign_text(&vs, v, static_cast<uint32_t>(strlen(v)));
        table->set_bag_string(bag, &ks, &vs);
        rover_string_release(&vs);
        rover_string_release(&ks);
    };
    put_str("DefaultServerHost1", "unresolvable.invalid");
    put_str("DefaultServerHost2", "fallback2.example");
    OA_CHECK(table->attach_with_settings(9125, bag));
    reset_run_state();
    // Dial a server location whose own host is missing so DefaultServerHost2 resolves it,
    // using YardPort (9125) rather than default_yard_port (9120).
    OA_CHECK(
        table->start_login("NoSuchServer", "monarch", nullptr, on_progress, on_alert, on_disconnect)
    );
    const RoverConnection& ym = rover_link(*g_rover_state, RoverLinkId::YardMaster);
    OA_CHECK(strcmp(ym.address, "127.0.0.1") == 0 && ym.port == 9125);

    // YardPort bounds: 0xffff is accepted; 0 and 0x10000 fall back to default_yard_port (9120).
    RoverString k_port{};
    rover_string_assign_text(&k_port, "YardPort", 8);
    auto check_port = [&](uint32_t bag_port, uint16_t expected_port) {
        g_rover_state->login_started = false;
        g_rover_state->resolved_server[0] = '\0';
        OA_CHECK(table->set_field_uint(g_rover_state->settings, &k_port, bag_port));
        OA_CHECK(table->start_login(
            "NoSuchServer", "monarch", nullptr, on_progress, on_alert, on_disconnect
        ));
        OA_CHECK(rover_link(*g_rover_state, RoverLinkId::YardMaster).port == expected_port);
    };
    check_port(0xffffu, 0xffffu);
    check_port(0u, kKingdomsYardPort);
    check_port(0x10000u, kKingdomsYardPort);
    rover_string_release(&k_port);

    // A login keeps a name of sixteen characters in both games.
    const auto kept_name = [&](const char* typed) {
        g_rover_state->login_started = false;
        OA_CHECK(
            table->start_login("NoSuchServer", typed, nullptr, on_progress, on_alert, on_disconnect)
        );
        return std::string(g_rover_state->username);
    };
    for (const auto* profile : {&oa::rover::totala_profile(), &oa::rover::kingdoms_profile()}) {
        oa::rover::set_active_profile(profile);
        OA_CHECK(kept_name("Fifteen-letters") == "Fifteen-letters");
        OA_CHECK(kept_name("Sixteen--letters") == "Sixteen--letters");
        OA_CHECK(kept_name("Seventeen-letters") == "Seventeen-letter");
    }
    table->detach();
}

void check_baked_list_and_session() {
    const oa::rover::GameProfile& kg = oa::rover::kingdoms_profile();
    const oa::rover::GameProfile& ta = oa::rover::totala_profile();
    OA_CHECK(kg.baked_master_servers != nullptr && kg.baked_master_servers_size > 0);
    OA_CHECK(kg.baked_master_servers == ta.baked_master_servers);
    OA_CHECK(kg.baked_master_servers_size == ta.baked_master_servers_size);

    RoverServerList from_file{};
    OA_CHECK(rover_servers_read(from_file, OA_BAKED_MASTER_SERVERS_PATH));
    OA_CHECK(from_file.count == 1 && strcmp(from_file.entries[0].name, "alpha") == 0);
    OA_CHECK(strcmp(from_file.entries[0].domain, "clusters.coreprime.net") == 0);
    OA_CHECK(from_file.entries[0].cluster_size == 2);
    OA_CHECK(strcmp(from_file.entries[0].location, "CorePrime (Alpha)") == 0);
    rover_servers_clear(from_file);

    // Session integration: rover_session_service(kingdoms_profile()) selects Kingdoms' profile
    // immediately, activates cleanly while Kingdoms' profile is already active, and re-applies
    // Kingdoms' profile on activate even if active_profile was changed beforehand.
    remove("boneyards/serv_sav.byd");
    remove("boneyards/server.byd");
    oa::rover::set_active_profile(&ta);
    oa::boneyards::BoneyardsService service =
        oa::boneyards::rover_session_service(oa::rover::kingdoms_profile());
    OA_CHECK(oa::rover::active_profile().default_yard_port == kKingdomsYardPort);
    OA_CHECK(service.activate(service.user) == oa::boneyards::ActivationResult::ok);
    OA_CHECK(oa::rover::active_profile().default_yard_port == kKingdomsYardPort);
    OA_CHECK(strcmp(rover_service_name(RoverService::HouseManager), "HousesManager") == 0);
    OA_CHECK(strcmp(service.current_server(service.user), "CorePrime (Alpha)") == 0);
    service.close(service.user);

    oa::rover::set_active_profile(&ta);
    OA_CHECK(service.activate(service.user) == oa::boneyards::ActivationResult::ok);
    OA_CHECK(oa::rover::active_profile().default_yard_port == kKingdomsYardPort);
    OA_CHECK(strcmp(rover_service_name(RoverService::HouseManager), "HousesManager") == 0);
    service.close(service.user);

    // Default rover_session_service() restores Total Annihilation's profile.
    oa::boneyards::BoneyardsService ta_service = oa::boneyards::rover_session_service();
    OA_CHECK(ta_service.activate(ta_service.user) == oa::boneyards::ActivationResult::ok);
    OA_CHECK(oa::rover::active_profile().default_yard_port == 9110);
    OA_CHECK(strcmp(rover_service_name(RoverService::HouseManager), "HouseManager") == 0);
    ta_service.close(ta_service.user);
}

} // namespace

int main() {
    const auto temporary_value = oa::platform::environment_value("TMPDIR");
    const char* temporary = temporary_value ? temporary_value->c_str() : nullptr;
    char directory[512];
    snprintf(
        directory,
        sizeof directory,
        "%s/rover-kingdoms-login-test-%d",
        temporary && *temporary ? temporary : ".",
        static_cast<int>(process_id())
    );
    make_directory(directory);
    OA_CHECK(change_directory(directory) == 0);
    make_directory("boneyards");

    g_native = rover_native_platform();
    oa::rover::test::scripted_server_install(
        g_fake, g_native, {kKingdomsYardPort, kKingdomsBoneyardPort, answer, nullptr}
    );
    g_fake.ipv4_lookup = fake_lookup;
    rover_use_platform(&g_fake);

    const oa::rover::GameProfile& kg = oa::rover::kingdoms_profile();
    const oa::rover::GameProfile& ta = oa::rover::totala_profile();

    // Full Kingdoms login passes.
    const LoginRunResult full = run_kingdoms_login_once(kg);
    OA_CHECK(full.cluster_ok);
    OA_CHECK(full.settings_ok);
    OA_CHECK(full.login_ok);
    OA_CHECK(full.houses_ok);
    OA_CHECK(full.logout_ok);

    // Each profile field flipped to TA's value causes its check to fail.
    {
        oa::rover::GameProfile bad_port = kg;
        bad_port.default_yard_port = ta.default_yard_port;
        const LoginRunResult r = run_kingdoms_login_once(bad_port);
        OA_CHECK(!r.login_ok && !r.settings_ok);
    }
    {
        oa::rover::GameProfile bad_service = kg;
        bad_service.houses_service_name = ta.houses_service_name;
        const LoginRunResult r = run_kingdoms_login_once(bad_service);
        OA_CHECK(r.login_ok && !r.houses_ok);
    }
    {
        oa::rover::GameProfile bad_clusters = kg;
        bad_clusters.default_cluster_limit = ta.default_cluster_limit;
        const LoginRunResult r = run_kingdoms_login_once(bad_clusters);
        OA_CHECK(!r.settings_ok);
    }
    {
        oa::rover::GameProfile bad_keys = kg;
        bad_keys.settings_keys = ta.settings_keys;
        const LoginRunResult r = run_kingdoms_login_once(bad_keys);
        OA_CHECK(!r.settings_ok);
    }

    check_default_server_host_fallback();
    check_baked_list_and_session();

    oa::rover::set_active_profile(nullptr);
    rover_use_platform(nullptr);
    remove("http.log");
    remove("boneyards/serv_sav.byd");
    remove("boneyards/server.byd");
    remove_directory("boneyards");
    if (change_directory("..") == 0)
        remove_directory(directory);
    return oa::test::check_exit_status();
}
