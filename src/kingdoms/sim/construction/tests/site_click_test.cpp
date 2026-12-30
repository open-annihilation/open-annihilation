// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The module declares no routine. The parameters are the order mode of a
// building-site click, the command bit that says the site was accepted, and
// the two sounds that click plays. Calling the helper ends the program and
// names what it was given.

#include "oa/kingdoms/sim/construction.hpp"

#include "oa/kingdoms/core/game.hpp"

#include "oa/test/check.hpp"
#include "oa/test/program_end.hpp"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <type_traits>

namespace {
void check_parameters() {
    using oa::kingdoms::KingdomsGame;
    using namespace oa::kingdoms::sim::construction;
    std::printf(
        "parameters build_order_mode=%u placement_accepted=%u volume=%d priority=%d flag=%d\n",
        static_cast<unsigned>(build_order_mode),
        placement_accepted,
        site_sound_volume,
        site_sound_priority,
        site_sound_flag
    );
    std::printf("sounds ");
    std::fwrite(refused_site_sound.data(), 1, refused_site_sound.size(), stdout);
    std::fputc(' ', stdout);
    std::fwrite(accepted_site_sound.data(), 1, accepted_site_sound.size(), stdout);
    std::fputc('\n', stdout);
    std::printf("records game.order_mode game.command_flags game.mouse_keys\n");
    OA_CHECK(build_order_mode == 0x0e);
    OA_CHECK((std::is_same_v<decltype(KingdomsGame::order_mode), uint8_t>));
    OA_CHECK(placement_accepted == (1u << 7));
    OA_CHECK((placement_accepted & (placement_accepted - 1u)) == 0u);
    OA_CHECK((std::is_same_v<decltype(KingdomsGame::command_flags), uint32_t>));
    OA_CHECK((std::is_same_v<decltype(KingdomsGame::mouse_keys), uint32_t>));
    OA_CHECK(refused_site_sound == "notoktobuild");
    OA_CHECK(accepted_site_sound == "oktobuild");
    OA_CHECK(refused_site_sound != accepted_site_sound);
    OA_CHECK(site_sound_volume == 127);
    OA_CHECK(site_sound_volume >= 0);
    OA_CHECK(site_sound_volume <= 127);
    OA_CHECK(site_sound_priority == 7);
    OA_CHECK(site_sound_flag == 0);
}

void expect_named_end() {
    oa::test::expect_not_implemented("pending", [] {
        oa::kingdoms::sim::construction::not_implemented("pending");
    });
}

} // namespace

int main() {
    check_parameters();
    expect_named_end();
    return oa::test::check_exit_status();
}
