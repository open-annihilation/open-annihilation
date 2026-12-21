// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Starting a Kingdoms battle from the War Room (kingdoms_launch.hpp).
#include "oa/boneyards/kingdoms_launch.hpp"

#include "oa/boneyards/tunnel/overlay_route.hpp"
#include "oa/kingdoms/netgame/launch.hpp"
#include "oa/netgame/socket/overlay_route.hpp"

#include <atomic>
#include <iostream>

namespace oa::boneyards::kingdoms_launch {
namespace {

std::optional<LaunchPlan> g_pending{};
BattleRequester g_requester{};
bool g_session_ready{};
bool g_battle_role{};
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

/// The word a launch field's kind is printed as.
///
/// @param kind how the service sent the value
/// @return text, signed_number or unsigned_number
const char* field_kind_name(AnswerFieldKind kind) {
    switch (kind) {
    case AnswerFieldKind::text:
        return "text";
    case AnswerFieldKind::signed_number:
        return "signed_number";
    case AnswerFieldKind::unsigned_number:
        return "unsigned_number";
    }
    return "text";
}

/// Prints the unit-limit field of a launch reply, or the other keys when it is absent.
///
/// A field named max_units is taken ahead of maxunits. The password is never printed.
///
/// @param launch the reply whose fields are printed
void print_unit_limit(const LaunchReport& launch) {
    const TerritoryAnswerField* units = nullptr;
    const TerritoryAnswerField* units_alt = nullptr;
    std::string keys;
    if (launch.fields != nullptr) {
        for (const TerritoryAnswerField& field : launch.fields->fields) {
            if (field.key == "password")
                continue;
            if (field.key == "max_units") {
                if (units == nullptr)
                    units = &field;
                continue;
            }
            if (field.key == "maxunits") {
                if (units_alt == nullptr)
                    units_alt = &field;
                continue;
            }
            if (!keys.empty())
                keys += ' ';
            keys += field.key;
        }
    }
    const TerritoryAnswerField* limit = units != nullptr ? units : units_alt;
    if (limit != nullptr) {
        std::cout << "Kingdoms war room launch: unit limit " << limit->key << ' '
                  << field_kind_name(limit->kind) << ' ' << limit->value << '\n';
        return;
    }
    std::cout << "Kingdoms war room launch: unit limit absent";
    if (!keys.empty())
        std::cout << ' ' << keys;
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
    print_unit_limit(launch);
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
    g_session_ready = false;
}

void drop_launch() {
    g_pending.reset();
}

void note_battle_role(bool present) noexcept {
    g_battle_role = present;
}

bool battle_role_noted() noexcept {
    return g_battle_role;
}

void note_session_ready() noexcept {
    g_session_ready = true;
}

bool session_ready() noexcept {
    return g_session_ready;
}

void bind_battle_requester(BattleRequester requester) noexcept {
    g_requester = requester;
}

bool request_battle(bool hosting, const std::string& game_id, const std::string& password) {
    if (g_requester == nullptr)
        return false;
    return g_requester(
        hosting, hosting ? nullptr : game_id.c_str(), password.empty() ? nullptr : password.c_str()
    );
}

uint64_t direct_packets() noexcept {
    return oa::netgame::sock::overlay_direct_packets();
}

bool take_relay_failure() noexcept {
    return g_relay_failed.exchange(false);
}

} // namespace oa::boneyards::kingdoms_launch
