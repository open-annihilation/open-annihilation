// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// This battle's route through the relay, as the shared tunnel module
// installs it. The notice below is this game's relay-failure line.
#include "boneyards_launch.hpp"

#include "oa/boneyards/overlay_launch.hpp"
#include "oa/boneyards/tunnel/overlay_route.hpp"

#include <cstdint>

namespace oa::app {

void boneyards_console_show_notice(const char* text);

namespace {

namespace api = oa::app::netgame::extension_api;
namespace tunnel = oa::boneyards::tunnel;

/// Shows the relay-failure line once the shared route asks for it.
void show_relay_failure(void* /*context*/) {
    boneyards_console_show_notice(oa::boneyards::kRelayFailedText);
    api::post_battle_line(oa::boneyards::kRelayFailedText);
}

} // namespace

void boneyards_install_overlay_route(const oa::boneyards::OverlayLaunch& launch) noexcept {
    tunnel::install_overlay_route(launch, show_relay_failure);
}

void boneyards_remove_overlay_route() noexcept {
    tunnel::remove_overlay_route();
}

void boneyards_match_ended() noexcept {
    boneyards_remove_overlay_route();
}

bool boneyards_match_event_leaves(uint8_t event) noexcept {
    // MatchEvent::finished is 0 and MatchEvent::left is 2. torn_down (1) also
    // runs from bootstrap_match before the battle starts, so it is not a way
    // out; a real leave has already sent left.
    constexpr uint8_t finished = 0;
    constexpr uint8_t left = 2;
    return event == finished || event == left;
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
