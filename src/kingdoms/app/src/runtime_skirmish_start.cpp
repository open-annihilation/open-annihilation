// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Starting a skirmish battle: from the setup, or from a saved skirmish
// resumed, and the map stem the battle is named by.

#include "runtime_calls.hpp"

namespace oa::kingdoms::app {

namespace {

std::string map_stem(std::string_view path) {
    const auto slash = path.find_last_of("/\\");
    auto name = slash == std::string_view::npos ? path : path.substr(slash + 1);
    if (name.size() > 4) {
        const auto ext = name.substr(name.size() - 4);
        if (ext == ".tnt" || ext == ".TNT" || ext == ".ota" || ext == ".OTA")
            name.remove_suffix(4);
    }
    return std::string(name);
}

} // namespace

namespace runtime_calls {

bool resume_skirmish(Runtime& runtime, const char* path) {
    release_menu_pictures(runtime);
    auto battle = begin_battle(runtime.options, runtime.saves != nullptr, live_pace(runtime));
    const auto ground = prepare_skirmish_resume(*battle, path);
    if (!ground)
        return false;
    std::string report;
    const auto problem = check_terrain(
        runtime.keyboard,
        *runtime.store,
        map_stem(*ground),
        false,
        runtime.match_ticks.value_or(0),
        runtime.frame,
        report,
        runtime.match_completed,
        runtime.seed,
        runtime.trace_digest,
        nullptr,
        false,
        &runtime.ground,
        battle.get(),
        runtime.room ? &runtime.seats : nullptr,
        nullptr,
        runtime.sound.get(),
        &runtime.skirmish_rules,
        runtime.options.language(),
        nullptr,
        runtime.profile.get(),
        runtime.mutators,
        runtime.mutators_folder,
        runtime.no_mutators,
        {},
        {},
        {},
        {},
        nullptr,
        options::show_blood(runtime.options)
    );
    if (!problem.empty()) {
        runtime.pending.push_back(problem);
        return true;
    }
    runtime.pending.push_back(std::move(report));
    if (runtime.match_completed)
        enter_battle(runtime, std::move(battle));
    return true;
}

bool start_skirmish(Runtime& runtime) {
    release_menu_pictures(runtime);
    auto battle = begin_battle(runtime.options, runtime.saves != nullptr, live_pace(runtime));
    std::string report;
    // The edited room owns Play and Restart. A returned score room keeps the
    // map and seats the panel is showing.
    const auto* edited = runtime.skirmish && !runtime.room ? runtime.setup_battle.get() : nullptr;
    const auto problem = check_terrain(
        runtime.keyboard,
        *runtime.store,
        edited ? edited->map : runtime.maps.at(runtime.map_list.selection),
        false,
        runtime.match_ticks.value_or(0),
        runtime.frame,
        report,
        runtime.match_completed,
        runtime.seed,
        runtime.trace_digest,
        nullptr,
        false,
        &runtime.ground,
        battle.get(),
        edited ? nullptr : &runtime.seats,
        nullptr,
        runtime.sound.get(),
        &solo_rules(runtime),
        runtime.options.language(),
        edited,
        runtime.profile.get(),
        runtime.mutators,
        runtime.mutators_folder,
        runtime.no_mutators,
        {},
        runtime.user_folder,
        edited ? edited->map : runtime.maps.at(runtime.map_list.selection),
        {},
        nullptr,
        options::show_blood(runtime.options)
    );
    if (!problem.empty()) {
        runtime.pending.push_back(problem);
        return true;
    }
    runtime.pending.push_back(std::move(report));
    if (runtime.match_completed)
        enter_battle(runtime, std::move(battle));
    return true;
}

} // namespace runtime_calls

} // namespace oa::kingdoms::app
