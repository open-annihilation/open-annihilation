// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The lobby link on a platform whose sockets reach a scripted server in
// memory: a login runs through the yard master and a boneyard, and then each
// request the game queues must reach the socket on the link thread's first
// wake-up, woken by the queue's event and by nothing else.

#include "../src/sockets.h"
#include "../src/state.h"
#include "oa/platform/files.hpp"
#include "oa/platform/system.hpp"
#include "oa/rover/interface.h"
#include "oa/rover/platform.h"
#include "scripted_server.hpp"

#include <atomic>
#include <stdio.h>
#include <stdlib.h>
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

int failures = 0;

void check(bool condition, const char* what) {
    if (!condition) {
        fprintf(stderr, "FAIL: %s\n", what);
        fflush(stderr);
        ++failures;
    }
}

constexpr char kServerLocation[] = "Scripted Server";
constexpr uint16_t kYardMasterPort = 9110;
constexpr uint16_t kBoneyardPort = 9111;
constexpr uint32_t kUserId = 0x2a;
constexpr int32_t kLoginConfirmedStage = 8;
constexpr int kWaitLimitMs = 5000;
// How long the link thread must sleep before the link counts as idle.
constexpr int kIdleMs = 100;

// ---- the scripted server behind the fake sockets ------------------------------

// What the link thread's waits returned, counted in the fake event_wait_any.
std::atomic<int> g_link_wakes{0};
std::atomic<RoverEvent*> g_last_wake{nullptr};

// The first time the server saw each request: the wake count and the event
// of the wake that sent it.
struct Sighting {
    const char* command{};
    std::atomic<bool> seen{};
    int wakes{};
    RoverEvent* woken_by{};
};

Sighting g_sightings[] = {
    {"<S:command=get_profile>", false, 0, nullptr},
    {"<S:command=get_allegiance>", false, 0, nullptr},
    {"<S:command=get_census>", false, 0, nullptr},
    {"<S:command=logout>", false, 0, nullptr},
};

Sighting& sighting(const char* command) {
    for (Sighting& candidate : g_sightings) {
        if (strcmp(candidate.command, command) == 0)
            return candidate;
    }
    return g_sightings[0];
}

const RoverPlatform* g_native = nullptr;
RoverPlatform g_fake{};

// Answers one complete client record as the yard master or the boneyard.
// Network lock held; runs on the link thread, inside its send.
void answer(
    oa::rover::test::ScriptedRole role,
    oa::rover::test::ScriptedStream& stream,
    const char* record,
    void*
) {
    for (Sighting& candidate : g_sightings) {
        if (strstr(record, candidate.command) && !candidate.seen) {
            candidate.wakes = g_link_wakes;
            candidate.woken_by = g_last_wake;
            candidate.seen = true;
        }
    }
    if (role == oa::rover::test::ScriptedRole::YardMaster) {
        if (strstr(record, "<S:command=get_servers>"))
            oa::rover::test::scripted_server_reply(
                stream,
                "{[Rover<S:command=server_list><S:cluster_name=127.0.0.1><S:domain= >"
                "<I:cluster_size=0><S:name=Scripted Server><I:last=1>]}"
            );
        else if (strstr(record, "<S:command=connect>"))
            oa::rover::test::scripted_server_reply(
                stream, "{[Rover<S:command=connect_to><S:ip=127.0.0.1><I:port=9111><I:result=0>]}"
            );
        return;
    }
    if (strstr(record, "<S:command=connect_type>"))
        oa::rover::test::scripted_server_reply(
            stream,
            "{[Rover<S:command=connect_info><S:seed=scripted><S:type=server>"
            "<S:compression=text>]}"
        );
    else if (strstr(record, "<S:command=login>"))
        oa::rover::test::scripted_server_reply(
            stream, "{[Rover<S:command=login_confirmed><U:user_id=2a><U:area_id=1><I:result=0>]}"
        );
    else if (strstr(record, "<S:command=get_profile>"))
        oa::rover::test::scripted_server_reply(
            stream, "{[Rover<S:command=profile_info><U:user_id=2a><S:name=tester><I:last=1>]}"
        );
    else if (strstr(record, "<S:command=get_allegiance>"))
        oa::rover::test::scripted_server_reply(
            stream, "{[Rover<S:command=allegiances><S:array=CCAAI>]}"
        );
    else if (strstr(record, "<S:command=logout>"))
        oa::rover::test::scripted_server_reply(stream, "{[Rover<S:command=logout_confirmed>]}");
}

bool is_link_wait(RoverEvent* const* events, int32_t count) {
    if (!g_rover_state)
        return false;
    for (int32_t i = 0; i < count; ++i) {
        if (events[i] == g_rover_state->stop_event)
            return true;
    }
    return false;
}

int32_t counting_wait_any(RoverEvent* const* events, int32_t count, uint32_t timeout_ms) {
    int32_t index = g_native->event_wait_any(events, count, timeout_ms);
    if (index >= 0 && is_link_wait(events, count)) {
        g_last_wake = events[index];
        ++g_link_wakes;
    }
    return index;
}

// ---- the game's side ------------------------------------------------------------

const RoverInterface* g_rover = nullptr;
std::atomic<int32_t> g_stage{0};
std::atomic<bool> g_login_failed{false};
std::atomic<int> g_profiles{0};
std::atomic<int> g_allegiances{0};
std::atomic<int> g_logouts{0};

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

void ROVER_CALL on_profile(bool ok, RoverPropertyBag*) {
    if (ok)
        ++g_profiles;
}

void ROVER_CALL on_allegiances(const char*) {
    ++g_allegiances;
}

void ROVER_CALL on_census(uint32_t, int32_t, int32_t, int32_t, int32_t, int32_t, int32_t) {
}

void ROVER_CALL on_activity(const char*) {
}

void ROVER_CALL on_logged_out() {
    ++g_logouts;
}

// A sleep of one millisecond can take much longer, so the waits are bounded by
// the clock. A clock that does not move stops after this many looks, which is
// a couple of seconds when each look sleeps, not several minutes.
constexpr int kWaitSpinCap = 2000;

bool clock_ran_out(uint32_t start) {
    return g_native->clock_ms() - start >= static_cast<uint32_t>(kWaitLimitMs);
}

// Pumps slot 5 until done() holds or the wait runs out.
bool pump_until(bool (*done)()) {
    const uint32_t start = g_native->clock_ms();
    for (int spins = 0; spins < kWaitSpinCap; ++spins) {
        g_rover->pump_events();
        if (done() || clock_ran_out(start))
            break;
        g_native->sleep_ms(1);
    }
    return done();
}

// Waits, without pumping, until the link thread has slept for kIdleMs.
bool wait_until_idle() {
    const uint32_t start = g_native->clock_ms();
    int wakes = g_link_wakes;
    uint32_t quiet_from = g_native->clock_ms();
    for (int spins = 0; spins < kWaitSpinCap && !clock_ran_out(start); ++spins) {
        g_native->sleep_ms(1);
        const uint32_t now = g_native->clock_ms();
        if (g_link_wakes != wakes) {
            wakes = g_link_wakes;
            quiet_from = now;
        } else if (now - quiet_from >= static_cast<uint32_t>(kIdleMs)) {
            return true;
        }
    }
    return false;
}

bool wait_until_seen(const char* command) {
    const uint32_t start = g_native->clock_ms();
    for (int spins = 0; spins < kWaitSpinCap && !sighting(command).seen; ++spins) {
        if (clock_ran_out(start))
            break;
        g_native->sleep_ms(1);
    }
    return sighting(command).seen;
}

// Checks that command went out on the first link wake-up counted after
// wakes_before, and that the boneyard queue's event caused that wake-up.
void check_sent_on_first_wake(const char* command, int wakes_before, const char* what) {
    const Sighting& seen = sighting(command);
    char label[160];
    snprintf(label, sizeof label, "%s reaches the socket", what);
    check(seen.seen, label);
    snprintf(label, sizeof label, "%s is sent on the link thread's first wake-up", what);
    check(seen.wakes == wakes_before + 1, label);
    snprintf(label, sizeof label, "%s: the boneyard queue's event woke the link", what);
    RoverEvent* queue_event =
        g_rover_state->outbound[static_cast<int32_t>(RoverLinkId::Boneyard1)].ready;
    check(seen.woken_by == queue_event, label);
}

void run_session() {
    check(g_rover->activate(), "activate");
    check(
        g_rover->start_login(
            kServerLocation, "tester", "secret", on_progress, on_alert, on_disconnect
        ),
        "start_login"
    );
    check(
        pump_until([] { return g_stage == kLoginConfirmedStage || g_login_failed; }) &&
            !g_login_failed,
        "the login runs through the yard master and the boneyard"
    );
    check(
        pump_until([] { return oa::rover::test::scripted_server_yard_master_closed(); }),
        "the yard master link closes after the redirect"
    );
    check(wait_until_idle(), "the link goes idle after the login");

    // What the game asks for first: the dossier.
    int wakes = g_link_wakes;
    g_rover->request_get_profile(kUserId, on_profile, nullptr);
    wait_until_seen("<S:command=get_profile>");
    check_sent_on_first_wake("<S:command=get_profile>", wakes, "get_profile");
    check(pump_until([] { return g_profiles > 0; }), "the dossier arrives");

    // The galaxy screen's two requests, queued together: the first goes out
    // on the first wake-up; the queue stays signalled for the second.
    check(wait_until_idle(), "the link goes idle after the dossier");
    wakes = g_link_wakes;
    g_rover->request_allegiance(on_allegiances);
    g_rover->request_census(0, on_census, on_activity);
    wait_until_seen("<S:command=get_census>");
    check_sent_on_first_wake("<S:command=get_allegiance>", wakes, "get_allegiance");
    check(sighting("<S:command=get_census>").seen, "get_census reaches the socket");
    check(pump_until([] { return g_allegiances > 0; }), "the allegiances arrive");

    check(wait_until_idle(), "the link goes idle before the logout");
    wakes = g_link_wakes;
    g_rover->send_logout(static_cast<int32_t>(kUserId), on_logged_out);
    wait_until_seen("<S:command=logout>");
    check_sent_on_first_wake("<S:command=logout>", wakes, "logout");
    check(pump_until([] { return g_logouts > 0; }), "the logout is confirmed");
    g_rover->deactivate();
}

// The fake network answers numeric hosts only, so a link never waits on a
// name lookup that nothing answers.
bool lookup_numeric_only(const char* host, uint32_t* out_address) {
    return g_native != nullptr && g_native->ipv4_parse != nullptr &&
           g_native->ipv4_parse(host, out_address);
}

bool saved_server_is_numeric() {
    if (g_rover_state == nullptr || g_rover_state->servers.entries == nullptr)
        return false;
    const RoverServerEntry* saved = nullptr;
    for (int32_t i = 0; i < g_rover_state->servers.count; ++i) {
        if (strcmp(g_rover_state->servers.entries[i].location, kServerLocation) == 0)
            saved = &g_rover_state->servers.entries[i];
    }
    uint32_t address = 0;
    return saved != nullptr && saved->cluster_size == 0 && saved->domain[0] == ' ' &&
           g_native->ipv4_parse(saved->name, &address);
}

} // namespace

int main() {
    const auto temporary_value = oa::platform::environment_value("TMPDIR");
    const char* temporary = temporary_value ? temporary_value->c_str() : nullptr;
    char directory[512];
    snprintf(
        directory,
        sizeof directory,
        "%s/rover-link-test-%d",
        temporary && *temporary ? temporary : ".",
        static_cast<int>(process_id())
    );
    make_directory(directory);
    if (change_directory(directory) != 0) {
        fprintf(stderr, "cannot prepare %s\n", directory);
        return 1;
    }
    make_directory("boneyards");
    FILE* servers = oa::platform::open_file("boneyards/serv_sav.byd", "wb");
    if (!servers) {
        fprintf(stderr, "cannot write boneyards/serv_sav.byd\n");
        return 1;
    }
    fprintf(servers, "127.0.0.1\t \t0\t%s\tD\r\n", kServerLocation);
    fclose(servers);

    g_native = rover_native_platform();
    oa::rover::test::scripted_server_install(
        g_fake, g_native, {kYardMasterPort, kBoneyardPort, answer, nullptr}
    );
    // A poll before connect can report a hang-up on a newly created socket.
    // Check the table at that instant for both legs of the login.
    static const auto connect_start = g_fake.tcp_connect_start;
    static std::atomic<bool> watched_before_connect{false};
    g_fake.tcp_connect_start = [](RoverSocket socket, uint32_t address, uint16_t port) {
        RoverNetEvents events{};
        if (rover_sockets_collect(socket, &events) == 0)
            watched_before_connect = true;
        return connect_start(socket, address, port);
    };
    g_fake.event_wait_any = counting_wait_any;
    g_fake.ipv4_lookup = lookup_numeric_only;
    rover_use_platform(&g_fake);

    rover_get_interface(&g_rover);
    check(g_rover->attach(), "attach");
    if (g_rover_state) {
        // The test saved a numeric server above. Reading back anything else is
        // a fault of the server list, and the session would need a name lookup.
        const bool numeric = saved_server_is_numeric();
        check(numeric, "the saved server reads back as the numeric address written");
        if (numeric)
            run_session();
        g_rover->detach();
    }
    rover_use_platform(nullptr);
    check(!watched_before_connect, "only watch sockets once their connect has started");

    remove("http.log");
    remove("boneyards/serv_sav.byd");
    remove_directory("boneyards");
    if (change_directory("..") == 0)
        remove_directory(directory);
    if (failures)
        return 1;
    puts("rover link: ok");
    return 0;
}
