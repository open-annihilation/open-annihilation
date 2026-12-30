// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// This battle's route through the relay, as the shared tunnel module
// installs it. The notice below is this game's relay-failure line.
#include "boneyards_launch.hpp"

#include "oa/boneyards/overlay_launch.hpp"
#include "oa/boneyards/tunnel/overlay_route.hpp"

#include <cstdint>
#include <utility>

namespace oa::app {

void boneyards_console_show_notice(const char* text);

namespace {

namespace api = oa::app::netgame::extension_api;
namespace tunnel = oa::boneyards::tunnel;

/// The player has left the match, and it is not torn down yet.
bool g_match_left = false;

/// Shows the relay-failure line once the shared route asks for it.
void show_relay_failure(void* /*context*/) {
    boneyards_console_show_notice(oa::boneyards::kRelayFailedText);
    api::post_battle_line(oa::boneyards::kRelayFailedText);
}

} // namespace

void boneyards_install_overlay_route(const oa::boneyards::OverlayLaunch& launch) noexcept {
    g_match_left = false;
    tunnel::install_overlay_route(launch, show_relay_failure);
}

void boneyards_remove_overlay_route() noexcept {
    tunnel::remove_overlay_route();
}

void boneyards_match_ended() noexcept {
    boneyards_remove_overlay_route();
}

bool boneyards_match_event_ends(uint8_t event) noexcept {
    constexpr uint8_t finished = 0;
    constexpr uint8_t torn_down = 1;
    constexpr uint8_t left = 2;
    if (event == left)
        g_match_left = true;
    if (event == torn_down)
        return std::exchange(g_match_left, false);
    return event == finished;
}

void boneyards_overlay_lost(bool match_still_played) noexcept {
    if (match_still_played)
        return;
    boneyards_remove_overlay_route();
}

void boneyards_runtime_released() noexcept {
    boneyards_remove_overlay_route();
}

void boneyards_pump_overlay_route() noexcept {
    tunnel::pump_overlay_route();
}

} // namespace oa::app
