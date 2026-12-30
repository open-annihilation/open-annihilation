// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Starting a Kingdoms battle from the War Room (kingdoms_launch.hpp).
#include "oa/boneyards/kingdoms_launch.hpp"

#include "oa/boneyards/tunnel/overlay_route.hpp"
#include "oa/kingdoms/netgame/launch.hpp"
#include "oa/netgame/socket/overlay_route.hpp"

#include <atomic>
#include <charconv>
#include <iostream>

namespace oa::boneyards::kingdoms_launch {
namespace {

std::optional<LaunchPlan> g_pending{};
std::atomic<bool> g_relay_failed{};

/// Marks the relay failure the shared route reports, for the War Room
/// to show the player.
void show_relay_failure(void*) {
    g_relay_failed.store(true);
}

/// Copies a reply text, which lives only for the call.
///
/// @param text the text, or null
/// @return the copy, empty for null
std::string copy_text(const char* text) {
    return text != nullptr ? std::string(text) : std::string{};
}

/// The reply's game type. For Fun is 0. -1 when the reply did not name one.
int32_t wire_type_of(const LaunchReport& launch) {
    if (launch.fields == nullptr)
        return -1;
    const ServiceAnswerField* field = launch.fields->find("game_type");
    if (field == nullptr || field->kind == AnswerFieldKind::text || field->value.empty())
        return -1;
    int32_t number = 0;
    const char* end = field->value.data() + field->value.size();
    const auto parsed = std::from_chars(field->value.data(), end, number);
    if (parsed.ec != std::errc{} || parsed.ptr != end)
        return -1;
    return number;
}

/// Prints the limit read into the setup, or the available keys except the password.
void print_unit_limit(const LaunchReport& launch, const LaunchSetup& read) {
    std::cout << "Kingdoms war room launch: unit limit ";
    if (!read.unit_limit_source.empty()) {
        std::cout << read.unit_limit_source << ' ' << read.setup.max_units << '\n';
        return;
    }
    std::cout << "absent";
    if (launch.fields != nullptr)
        for (const auto& field : launch.fields->fields)
            if (field.key != "password")
                std::cout << ' ' << field.key;
    std::cout << '\n';
}

} // namespace

bool note_launch(
    const LaunchReport& launch,
    const OverlayLaunch* overlay,
    const LaunchPlayer& player,
    std::string* notice
) {
    if (launch.result != 0)
        return false;
    LaunchSetup read = read_launch_setup(launch, player);
    if (!read.launches) {
        if (notice != nullptr)
            *notice = std::move(read.notice);
        return false;
    }
    LaunchPlan plan{};
    plan.setup = read.setup;
    plan.hosting = launch.creator;
    plan.game_id = copy_text(launch.game_id);
    plan.session = copy_text(launch.session);
    plan.address = copy_text(launch.address);
    plan.password = copy_text(launch.password);
    plan.mission = copy_text(launch.mission);
    plan.player = copy_text(player.name);
    plan.area_id = launch.area_id;
    plan.wire_type = wire_type_of(launch);
    if (overlay != nullptr) {
        plan.has_overlay = true;
        plan.overlay = *overlay;
        plan.hosting = overlay->creator;
    }
    g_pending = std::move(plan);
    const auto& stored = *g_pending;
    std::cout << "Kingdoms war room launch: " << (stored.hosting ? "host" : "join") << " session "
              << stored.session << " address " << stored.address
              << (stored.has_overlay ? " overlay" : " plain") << '\n';
    print_unit_limit(launch, read);
    if (!stored.game_id.empty() && !stored.session.empty() && stored.game_id != stored.session)
        std::cout << "Kingdoms war room launch: game id differs\n";
    std::cout << std::flush;
    return true;
}

std::optional<LaunchPlan> take_launch() {
    auto plan = std::move(g_pending);
    g_pending.reset();
    if (plan)
        *oa::kingdoms::netgame::launch::net_get_online_launch_block() = plan->setup;
    if (plan && plan->has_overlay)
        oa::boneyards::tunnel::install_overlay_route(plan->overlay, show_relay_failure);
    return plan;
}

bool launch_pending() noexcept {
    return g_pending.has_value();
}

void finish_launch() {
    oa::boneyards::tunnel::remove_overlay_route();
    *oa::kingdoms::netgame::launch::net_get_online_launch_block() = {};
}

void drop_launch() {
    g_pending.reset();
}

uint64_t direct_packets() noexcept {
    return oa::netgame::sock::overlay_direct_packets();
}

bool take_relay_failure() noexcept {
    return g_relay_failed.exchange(false);
}

} // namespace oa::boneyards::kingdoms_launch
