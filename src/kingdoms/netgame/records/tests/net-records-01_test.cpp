// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The named routines are the ones not implemented yet. The record layout is
// checked against the literal arrays below. Calling a declared routine ends
// the program with its name.

#include "oa/kingdoms/netgame/records.hpp"

#include "oa/test/check.hpp"

#include <cstdint>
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
    "net_pack_path_state",
    "net_send_player_setup",
    "net_send_shared_resource",
    "net_send_status_handshake",
    "net_send_player_status",
    "net_handle_player_status",
    "net_send_shared_dword",
    "net_send_directed_byte",
    "net_handle_directed_byte",
    "net_checksum_unit_names",
    "net_send_unit_name_list",
    "net_match_watcher_names",
    "net_handle_unit_name_list",
    "net_accept_unit_name_list",
    "net_send_unit_state",
    "net_write_unit_full_state",
    "net_init_packet_field_table",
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
    using oa::kingdoms::netgame::records::not_implemented_count;
    using oa::kingdoms::netgame::records::not_implemented_routines;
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
    using oa::kingdoms::netgame::records::record_slot_count;
    const auto numbers = oa::kingdoms::netgame::records::kingdoms_record_layout();
    static_assert(std::size(k_lengths) == record_slot_count);
    static_assert(std::size(k_phases) == record_slot_count);
    std::printf(
        "layout first=%u last=%u self=%u..%u\n",
        numbers.first_type,
        numbers.last_type,
        numbers.self_sized_first,
        numbers.self_sized_last
    );
    OA_CHECK(numbers.first_type == 0x02);
    OA_CHECK(numbers.last_type == 0x2e);
    OA_CHECK(numbers.self_sized_first == 0x2c);
    OA_CHECK(numbers.self_sized_last == 0x2e);
    for (std::size_t type = 0; type < record_slot_count; ++type) {
        OA_CHECK(numbers.length[type] == k_lengths[type]);
        OA_CHECK(numbers.phase[type] == k_phases[type]);
    }
    OA_CHECK(numbers.length[0x05] == 299);
    OA_CHECK(numbers.length[0x1e] == 157);
    OA_CHECK(numbers.length[0x2c] == 3 && numbers.length[0x2d] == 3 && numbers.length[0x2e] == 4);
    OA_CHECK(numbers.phase[0x02] == 3 && numbers.phase[0x14] == 1 && numbers.phase[0x2c] == 2);
    OA_CHECK(numbers.phase[0x04] == 0 && numbers.phase[0x2b] == 0);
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

/// Broken session bindings must stop before accessing a seat or a pool.
struct IncompleteSession {
    oa::kingdoms::KingdomsGame game{};
    oa::kingdoms::KingdomsNetSession network{};
    oa::kingdoms::sim::core::units::UnitEnv world{};
    oa::kingdoms::KingdomsPlayerInfo info[11]{};
    uint8_t packet[31]{};
    oa::kingdoms::netgame::records::Session session{game, network, world, info, packet};
};

void missing_owner() {
    IncompleteSession f;
    oa::kingdoms::KingdomsUnit unit{};
    unit.seat = 12;
    net_send_unit_spawn(f.session, unit);
}

void missing_pool() {
    IncompleteSession f;
    oa::kingdoms::KingdomsPlayerPool pool{};
    f.world.pools = &pool;
    f.world.pool_count = 0;
    f.game.send_enable = 1;
    f.game.match_phase = 3;
    f.game.players[0].occupied = 1;
    f.game.players[0].status = 1;
    f.game.players[0].directplay_id = 12;
    f.game.players[9].occupied = 1;
    f.game.players[9].index = 9;
    f.game.players[9].status = 3;
    f.game.players[9].directplay_id = 42;
    f.network.receive_from = 42;
    f.network.receive_to = 12;
    f.session.hooks.receive = [](void*,
                                 std::span<uint8_t> packet,
                                 oa::kingdoms::KingdomsNetSession&,
                                 oa::kingdoms::netgame::records::SessionNotice&) -> size_t {
        if (packet[0])
            return 0;
        packet[0] = 40;
        return 6;
    };
    f.session.hooks.tick = [](void*) -> uint32_t { return 0; };
    (void)net_dispatch_records(f.session);
}

void call_setup() {
    oa::kingdoms::netgame::records::net_send_player_setup();
}

void call_counter() {
    oa::kingdoms::netgame::records::net_send_shared_dword();
}
#endif

} // namespace

int main() {
    check_names();
    check_layout();
#ifndef _WIN32
    expect_not_implemented("unit seat", missing_owner);
    expect_not_implemented("player pool", missing_pool);
    expect_not_implemented("net_send_player_setup", call_setup);
    expect_not_implemented("net_send_shared_dword", call_counter);
#endif
    return oa::test::check_exit_status();
}
