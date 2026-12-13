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
    "sim_try_vtol_land_if_can",
    "sim_order_be_carried",
    "sim_order_make_selectable",
    "sim_order_wait_for_attack",
    "sim_order_wait",
    "sim_order_build_weapon_and_self_destruct",
    "sim_order_stop",
    "sim_order_self_destruct_fg",
    "sim_order_paralyze",
    "sim_order_get_built",
    "sim_order_attack_no_move",
    "sim_order_activate",
    "sim_order_deactivate",
    "sim_order_cloak_on",
    "sim_order_cloak_off",
    "sim_order_standing_move_order",
    "sim_order_standing_fire_order",
    "sim_order_attack_kamikaze",
    "sim_order_standby_wander_and_move_ground_formation",
    "sim_order_move_ground_formation_standby",
    "sim_order_move_ground",
    "sim_order_park",
    "sim_order_suppress",
    "sim_order_attack_chase",
    "sim_order_follow_ground",
    "sim_order_resurrect",
    "sim_order_reclaim",
    "sim_step_off_formation",
    "sim_order_standby_mine",
    "sim_order_attack_special",
    "sim_order_move_seek_pickup",
    "sim_activate_around_unit",
    "sim_jitter_near_unit",
    "sim_walk_builder_orders",
    "sim_tick_builder",
    "sim_gather_build_candidates",
    "sim_issue_building_build",
    "sim_seek_build_site",
    "sim_gate_building_build",
    "sim_tick_build_queue",
    "sim_insert_sorted",
    "sim_pick_nearby_slot",
    "sim_order_vtol_get_repaired",
    "sim_step_vtol_air_order",
    "sim_order_vtol_standby_and_vtol_move_formation",
    "sim_order_vtol_move_formation_standby",
    "sim_order_vtol_unload",
    "sim_order_vtol_evade",
    "sim_order_vtol_seek_attack",
    "sim_order_vtol_follow",
    "sim_order_vtol_landing",
    "sim_order_vtol_pickup",
    "sim_query_landing_pad",
    "sim_order_vtol_patrol",
    "sim_order_air_to_air",
    "sim_order_air_strike",
    "sim_order_air_to_ground",
    "sim_order_vtol_reclaim_area",
    "sim_order_vtol_mobile_build",
    "sim_order_vtol_reclaim",
    "sim_issue_mobile_build",
    "sim_issue_build_by_name",
    "sim_script_start_building",
    "sim_save_unit_type_name",
    "sim_lookup_unit_type_name",
    "sim_parse_build_script",
    "sim_lookup_build_script",
    "sim_issue_pickup",
    "sim_queue_chosen_order",
    "sim_resolve_order_command",
    "sim_choose_order_script",
    "sim_probe_placement",
    "sim_parse_order_text",
    "sim_scan_live_units",
    "sim_order_span_point",
    "sim_order_span",
    "sim_order_within_span",
    "net_send_unit_activity",
    "sim_collect_units",
    "sim_issue_build_or_move",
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
