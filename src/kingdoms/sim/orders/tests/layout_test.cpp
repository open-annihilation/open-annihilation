// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The named routines are the ones not implemented yet. Calling
// not_implemented ends the program and prints the name.

#include "oa/kingdoms/sim/orders.hpp"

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
    "sim_tick_backup_squad",
    "sim_save_unit_type_name",
    "sim_lookup_unit_type_name",
    "sim_parse_build_script",
    "sim_lookup_build_script",
    "sim_probe_placement",
    "find_placed_unit",
    "sim_parse_order_text",
    "can_repair_target",
    "carried_cargo_size",
    "transport_can_load",
    "sim_scan_live_units",
    "sim_order_span_point",
    "sim_order_span",
    "sim_order_within_span",
    "sim_init_seat_grids",
    "sim_apply_scaled_repair",
    "text_match_resting_cursor",
    "sim_advance_build_remaining",
    "sim_mark_unless_script_bit",
    "sim_find_named_index",
    "sim_named_record_at",
    "sim_replace_bound_object",
    "sim_send_local_unit_chat",
};

void check_names() {
    using oa::kingdoms::sim::orders::not_implemented_count;
    using oa::kingdoms::sim::orders::not_implemented_routines;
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

#ifndef _WIN32
void expect_not_implemented(const char* name) {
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
            oa::kingdoms::sim::orders::not_implemented(name);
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
#endif

} // namespace

int main() {
    check_names();
#ifndef _WIN32
    expect_not_implemented("sim_try_vtol_land_if_can");
#endif
    return oa::test::check_exit_status();
}
