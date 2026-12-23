// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Recorded games: readying and watching one, the playback menu and its
// listed recordings, and stopping a recording that plays.

#include "runtime_calls.hpp"

namespace oa::kingdoms::app {

namespace runtime_calls {

std::string ready_watch(
    const Runtime& runtime,
    const std::filesystem::path& path,
    std::unique_ptr<oa::kingdoms::session::demo::Watch>& ready
) {
    using oa::kingdoms::session::demo::Watch;
    ready = std::make_unique<Watch>(oa::kingdoms::session::demo::prepare_watch(path));
    if (!ready->problem.empty())
        return ready->problem;
    const auto mod = played_mod(runtime);
    if (ready->names_mod && ready->mod != mod)
        return ready->mod.empty() ? "The recording was played without a mod."
                                  : "The recording was played with the mod " + ready->mod + ".";
    if (!runtime.terrain_map.empty() && !same_name(runtime.terrain_map, ready->map))
        return "The recording was played on " + ready->map + ".";
    return {};
}

std::string
start_watch(Runtime& runtime, std::unique_ptr<oa::kingdoms::session::demo::Watch> watch) {
    release_menu_pictures(runtime);
    auto battle = begin_battle(runtime.options, true, live_pace(runtime));
    std::string report;
    const auto problem = check_terrain(
        runtime.keyboard,
        *runtime.store,
        watch->map,
        false,
        std::size_t{0},
        runtime.frame,
        report,
        runtime.match_completed,
        runtime.seed,
        runtime.trace_digest,
        nullptr,
        false,
        &runtime.ground,
        battle.get(),
        nullptr,
        nullptr,
        runtime.sound.get(),
        nullptr,
        runtime.options.language(),
        nullptr,
        runtime.profile.get(),
        {},
        runtime.mutators_folder,
        true,
        {},
        runtime.user_folder,
        watch->map,
        {},
        watch.get(),
        options::battle_visuals(runtime.options)
    );
    if (!report.empty())
        runtime.pending.push_back(std::move(report));
    if (!problem.empty())
        return problem;
    if (!runtime.match_completed)
        return "The recorded battle did not start.";
    runtime.watch = std::move(watch);
    enter_battle(runtime, std::move(battle));
    runtime.overlay.open_menu(
        battle_parent(runtime), {runtime.screen.width, runtime.screen.height}
    );
    return {};
}

void describe_listed(multiplayer::Recording& item) {
    namespace recording = oa::kingdoms::session::recording;
    recording::Summary seen;
    if (!recording::summarise_game(item.file, seen)) {
        const auto read = recording::read_file(item.file);
        recording::describe_recording(read, seen.players, seen.length, seen.refusal);
        seen.map = read.map;
        seen.game = read.game;
        seen.player = read.player;
        seen.relayed = read.relayed;
    }
    item.map = std::move(seen.map);
    item.players = std::move(seen.players);
    item.length = std::move(seen.length);
    item.refusal = std::move(seen.refusal);
    item.relay = seen.relayed;
    if (seen.relayed && !seen.game.empty())
        item.title =
            "Core Prime: game " + seen.game + (seen.player.empty() ? "" : ", " + seen.player);
}

void picture_listed(void* context, multiplayer::Recording& item) {
    const auto& runtime = *static_cast<const Runtime*>(context);
    if (!runtime.store)
        return;
    ui::screens_skirmish::Preview map;
    map.read(*runtime.store, item.map, runtime.played_side());
    if (map.image.palette_indices.empty())
        return;
    formats::gui::Widget card{};
    card.width = 140;
    card.height = 90;
    Frame drawn(card.width, card.height);
    map.draw(drawn, card);
    item.width = static_cast<uint32_t>(card.width);
    item.height = static_cast<uint32_t>(card.height);
    item.thumbnail.clear();
    for (const auto sample :
         std::span(drawn.pixels(), static_cast<std::size_t>(drawn.pixel_count()))) {
        const auto colour = present::output::expand_sample(sample);
        item.thumbnail.insert(
            item.thumbnail.end(), {colour.red, colour.green, colour.blue, UINT8_MAX}
        );
    }
}

std::string watch_recording(void* context, const std::filesystem::path& path) {
    auto& runtime = *static_cast<Runtime*>(context);
    if (!runtime.store)
        return "Playback is unavailable.";
    auto file = path;
    if (path.extension() == ".cgr1") {
        auto made = oa::kingdoms::session::recorder::import_relay_log(path, OA_ENGINE_VERSION);
        if (!made.problem.empty())
            return made.problem;
        if (made.logs != 0)
            runtime.pending.push_back(
                "Imported " + std::to_string(made.logs) + " relay logs into " +
                oa::platform::path_to_utf8(made.file.filename()) + "."
            );
        file = std::move(made.file);
    }
    std::unique_ptr<oa::kingdoms::session::demo::Watch> watch;
    if (auto problem = ready_watch(runtime, file, watch); !problem.empty())
        return problem;
    if (auto problem = start_watch(runtime, std::move(watch)); !problem.empty())
        return problem;
    // The battle draws and reads its own menus until the player stops watching.
    runtime.recordings = std::move(runtime.opponents);
    runtime.covered_menu.reset();
    return {};
}

bool stop_watching(Runtime& runtime, std::string problem) {
    runtime.pending.emplace_back("Stop watching");
    if (runtime.battle)
        runtime.pending.push_back(watched_units(*runtime.battle));
    runtime.playback_menu = false;
    if (runtime.paused) {
        const auto paused = std::move(runtime.paused);
        paused->restore(runtime);
    }
    runtime.covered_menu.reset();
    runtime.dialog = Destination::pause;
    release_battle(runtime);
    runtime.watch.reset();
    if (!runtime.recordings)
        return open_main_menu(runtime, runtime.script.earlier_menu);
    runtime.opponents = std::move(runtime.recordings);
    runtime.in_multiplayer = true;
    runtime.pending.emplace_back("Multiplayer screen " + std::string(runtime.opponents->current()));
    if (!problem.empty()) {
        runtime.pending.push_back(problem);
        runtime.opponents->refuse(std::move(problem));
    }
    runtime.overlay.open_menu("selectgame", {runtime.screen.width, runtime.screen.height});
    if (!compose_menu(runtime))
        return false;
    return draw_pointer(runtime);
}

bool open_playback_menu(Runtime& runtime) {
    if (!runtime.paused) {
        if (!runtime.frame) {
            fail(runtime, "The playback menu has no battle picture.");
            return false;
        }
        auto underneath = runtime.menu;
        runtime.paused = std::make_unique<PausedBattle>(runtime);
        if (!runtime.covered_menu)
            runtime.covered_menu = std::move(underneath);
    }
    if (auto error = read_panel(*runtime.store, battle_screens::playback_art(), runtime.panel_root);
        !error.empty()) {
        fail(runtime, std::move(error));
        return false;
    }
    if (!battle_screens::prepare_replay(runtime.panel_root)) {
        fail(runtime, "The playback menu is missing a button.");
        return false;
    }
    // The session owner sits between the asset store and the mixer.
    runtime.menu =
        std::make_shared<MenuInput>(runtime.panel_root, nullptr, nullptr, runtime.sound.get());
    if (!runtime.covered_menu)
        runtime.covered_menu = runtime.menu;
    runtime.dialog = Destination::pause;
    runtime.playback_menu = true;
    runtime.in_setup = false;
    runtime.in_multiplayer = false;
    runtime.pending.emplace_back(std::string("Playback menu ") + battle_screens::playback_name());
    const auto size = oa::ui::kit::Point{runtime.frame->width(), runtime.frame->height()};
    runtime.overlay.open_menu(battle_screens::playback_name(), size);
    return compose_menu(runtime) && draw_pointer(runtime);
}

} // namespace runtime_calls

} // namespace oa::kingdoms::app
