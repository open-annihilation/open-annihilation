// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The named routines are the ones not implemented yet, the record layout is the
// one a Kingdoms match gives the shared splitter, and calling a declared
// routine ends the program with its name.

#include "oa/kingdoms/netgame/records_port.hpp"

#include "oa/kingdoms/core/net.h"
#include "oa/netgame/unit_state.hpp"
#include "oa/netgame/wire.hpp"
#include "oa/test/check.hpp"

#include <cstdio>
#include <cstring>
#include <iterator>
#include <string_view>

#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {

constexpr std::string_view k_expected[] = {
    "net_send_map_tile_action",
    "net_send_map_tile_followup",
    "net_send_tile_damage",
    "net_pack_path_state",
    "net_exchange_machine_group",
    "net_send_player_setup",
    "net_send_disconnect",
    "net_send_alliance",
    "net_send_reject",
    "net_send_chat",
    "net_dispatch_records",
    "net_send_unit_spawn",
    "net_send_aim",
    "net_send_fire",
    "net_handle_aim",
    "net_handle_fire",
    "net_send_ping",
    "net_handle_ping",
    "net_send_shared_resource",
    "net_send_status_handshake",
    "net_send_player_status",
    "net_handle_player_status",
    "net_send_shared_dword",
    "net_send_colour",
    "net_send_colour_request",
    "net_send_directed_byte",
    "net_handle_directed_byte",
    "net_checksum_unit_names",
    "net_send_unit_name_list",
    "net_match_watcher_names",
    "net_handle_unit_name_list",
    "net_accept_unit_name_list",
    "net_send_unit_state",
    "net_write_unit_full_state",
};

constexpr uint16_t k_lengths[] = {
    0, 0, 9, 3, 0,  299, 31,  7,  9, 11, 35, 14, 6,  8, 22, 6, 4, 4,  5, 21, 1, 2, 2, 2,
    3, 6, 5, 9, 51, 5,   157, 10, 6, 10, 5,  17, 26, 3, 3,  5, 6, 15, 2, 0,  3, 3, 4,
};
constexpr uint8_t k_phases[] = {
    0, 0, 3, 3, 0, 3, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 1, 2, 3, 3,
    3, 3, 3, 3, 1, 1, 3, 3, 3, 3, 1, 3, 3, 3, 3, 3, 2, 2, 2, 0, 2, 1, 1,
};

void check_names() {
    using oa::kingdoms::netgame::records_port::not_implemented_count;
    using oa::kingdoms::netgame::records_port::not_implemented_routines;
    const auto names = not_implemented_routines();
    std::printf("not implemented %zu\n", names.size());
    OA_CHECK(names.size() == not_implemented_count);
    OA_CHECK(names.size() == std::size(k_expected));
    for (std::size_t i = 0; i < names.size() && i < std::size(k_expected); ++i) {
        std::fwrite(names[i].data(), 1, names[i].size(), stdout);
        std::fputc('\n', stdout);
        OA_CHECK(names[i] == k_expected[i]);
    }
}

void check_layout() {
    using oa::netgame::record_layout_count;
    const auto numbers = oa::kingdoms::netgame::records_port::kingdoms_record_layout();
    static_assert(oa::kingdoms::netgame::records_port::record_slot_count == record_layout_count);
    static_assert(std::size(k_lengths) == record_layout_count);
    static_assert(std::size(k_phases) == record_layout_count);
    oa::netgame::RecordLayout layout{};
    layout.first_type = numbers.first_type;
    layout.last_type = numbers.last_type;
    layout.self_sized_first = numbers.self_sized_first;
    layout.self_sized_last = numbers.self_sized_last;
    for (std::size_t type = 0; type < record_layout_count; ++type) {
        layout.length[type] = numbers.length[type];
        layout.phase[type] = numbers.phase[type];
    }
    std::printf(
        "layout first=%u last=%u self=%u..%u\n",
        layout.first_type,
        layout.last_type,
        layout.self_sized_first,
        layout.self_sized_last
    );
    OA_CHECK(layout.first_type == 0x02);
    OA_CHECK(layout.last_type == 0x2e);
    OA_CHECK(layout.self_sized_first == 0x2c);
    OA_CHECK(layout.self_sized_last == 0x2e);
    for (std::size_t type = 0; type < record_layout_count; ++type) {
        OA_CHECK(layout.length[type] == k_lengths[type]);
        OA_CHECK(layout.phase[type] == k_phases[type]);
    }
    OA_CHECK(layout.length[0x05] == 299);
    OA_CHECK(layout.length[0x1e] == 157);
    OA_CHECK(layout.length[0x2c] == 3 && layout.length[0x2d] == 3 && layout.length[0x2e] == 4);
    OA_CHECK(layout.phase[0x02] == 3 && layout.phase[0x14] == 1 && layout.phase[0x2c] == 2);
    OA_CHECK(layout.phase[0x04] == 0 && layout.phase[0x2b] == 0);
    OA_CHECK(OA_KINGDOMS_NET_CHANNEL_COUNT == 11);
    OA_CHECK(OA_KINGDOMS_NET_DEFAULT_RATE == 200);
    OA_CHECK(OA_KINGDOMS_NET_PAYLOAD_BYTES == 0x42a);
    OA_CHECK(OA_KINGDOMS_NET_RING_CAP == 0x400);
    OA_CHECK(OA_KINGDOMS_NET_PACKET_POOL == 100);
    OA_CHECK(OA_KINGDOMS_NET_PACKET_POOL_LIMIT == 0x6a3);
    OA_CHECK(OA_KINGDOMS_NET_BUFFER_START == 2);
    OA_CHECK(OA_KINGDOMS_NET_BUFFER_REUSE_AFTER == 0x21);
    OA_CHECK(oa::netgame::unit_state_soft_limit_bytes == 0x200);
}

#ifndef _WIN32
void expect_not_implemented(const char* name, void (*call)()) {
    int pipe_fds[2] = {-1, -1};
    OA_CHECK(pipe(pipe_fds) == 0);
    if (pipe_fds[0] < 0)
        return;
    std::fflush(nullptr);
    const pid_t child = fork();
    if (child == 0) {
        if (dup2(pipe_fds[1], STDERR_FILENO) != -1) {
            close(pipe_fds[0]);
            close(pipe_fds[1]);
            call();
        }
        _exit(1);
    }
    close(pipe_fds[1]);
    if (child < 0) {
        close(pipe_fds[0]);
        OA_CHECK(child > 0);
        return;
    }
    char text[128] = {};
    const ssize_t got = read(pipe_fds[0], text, sizeof text - 1);
    close(pipe_fds[0]);
    int status = 0;
    OA_CHECK(waitpid(child, &status, 0) == child);
    char expected[80];
    std::snprintf(expected, sizeof expected, "not implemented: %s\n", name);
    OA_CHECK(got > 0);
    OA_CHECK(std::strcmp(text, expected) == 0);
    OA_CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT);
}

void call_group() {
    oa::kingdoms::netgame::records_port::net_exchange_machine_group();
}

void call_setup() {
    oa::kingdoms::netgame::records_port::net_send_player_setup();
}

void call_ping() {
    oa::kingdoms::netgame::records_port::net_send_ping();
}

void call_counter() {
    oa::kingdoms::netgame::records_port::net_send_shared_dword();
}
#endif

} // namespace

int main() {
    check_names();
    check_layout();
#ifndef _WIN32
    expect_not_implemented("net_exchange_machine_group", call_group);
    expect_not_implemented("net_send_player_setup", call_setup);
    expect_not_implemented("net_send_ping", call_ping);
    expect_not_implemented("net_send_shared_dword", call_counter);
#endif
    return oa::test::check_exit_status();
}
