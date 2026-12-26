// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Recorded games: what the Library lists of one, readying and watching it, the
// playback menu, and stopping a recording that plays.

#include "runtime_calls.hpp"

namespace oa::kingdoms::app {

namespace runtime_calls {

bool records_games(const Runtime& runtime) {
    if (!runtime.net_record.empty())
        return true;
    if (runtime.headless)
        return false;
    return oa::app::replays_record_setting(
        prefs::load(runtime.preferences_file.value_or(prefs::default_file()))
    );
}

std::filesystem::path
next_recording(Runtime& runtime, std::string_view map, std::string_view asked) {
    const auto mod = played_mod(runtime);
    const auto name = oa::app::recording_file_name(
        asked.empty() ? oa::app::local_time_text("%Y-%m-%d %H%M") : std::string{},
        asked.empty() ? setup::titled_map_name(setup::shown_map_name(map)) : std::string(asked),
        oa::kingdoms::session::recorder::extension
    );
    const auto free =
        oa::app::free_file_name(name, oa::app::recordings_folder(runtime.user_folder, mod));
    return oa::app::recording_file(
        std::exchange(runtime.net_record, {}),
        runtime.user_folder,
        mod,
        oa::platform::path_from_utf8(free)
    );
}

std::string
recording_notice(Runtime& runtime, const std::filesystem::path& file, const std::string& problem) {
    auto line = problem.empty() ? "This game is being recorded as " +
                                      oa::platform::path_to_utf8(file.stem()) + "."
                                : "This game is not being recorded. " + problem;
    runtime.pending.push_back(line);
    return line;
}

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
        runtime.no_mutators,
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
    runtime.oa_screens->open_menu(battle_parent(runtime));
    return {};
}

bool fill_kingdoms_recording(
    void*, const std::filesystem::path& file, oa::data::replays::Replay& replay
) {
    namespace recording = oa::kingdoms::session::recording;
    recording::Summary seen;
    if (!recording::summarise_game(file, seen)) {
        const auto read = recording::read_file(file);
        if (read.kind == recording::Kind::unrecognized && read.problem.empty())
            return false;
        recording::describe_recording(read, seen.players, seen.length, seen.refusal);
        seen.map = read.map;
        seen.mod = read.mod;
        seen.game = read.game;
        seen.player = read.player;
        seen.relayed = read.relayed;
        seen.end_tick = read.last_tick;
        if (read.kind == recording::Kind::unrecognized)
            seen.refusal = read.problem;
    }
    replay.map = std::move(seen.map);
    replay.kind =
        seen.skirmish ? oa::data::replays::kind_skirmish : oa::data::replays::kind_multiplayer;
    replay.mod_id = std::move(seen.mod);
    replay.refusal = std::move(seen.refusal);
    // A recording that does not say when it was made was made when its file was.
    constexpr uint64_t second_ms = 1000;
    if (seen.started_ms >= second_ms)
        replay.recorded = static_cast<int64_t>(seen.started_ms / second_ms);
    constexpr uint64_t ticks_a_second = 30;
    replay.length_ms = seen.end_tick * second_ms / ticks_a_second;
    constexpr std::string_view between = ", ";
    std::string_view left = seen.players;
    while (!left.empty()) {
        const auto end = left.find(between);
        auto& player = replay.players.emplace_back();
        player.name = left.substr(0, end);
        player.number = static_cast<int32_t>(replay.players.size());
        left =
            end == std::string_view::npos ? std::string_view{} : left.substr(end + between.size());
    }
    // Neither a relay log nor the recording made of one names its map.
    if (seen.relayed && !seen.game.empty())
        replay.title =
            "Core Prime: game " + seen.game + (seen.player.empty() ? "" : ", " + seen.player);
    replay.needs_read = true;
    return true;
}

std::string watch_recording(Runtime& runtime, const std::filesystem::path& path) {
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
    runtime.watched_file = std::move(file);
    return {};
}

void open_recordings_library(void* context) {
    auto& runtime = *static_cast<Runtime*>(context);
    if (!runtime.oa_screens->open_recordings() && runtime.opponents)
        runtime.opponents->refuse("Recordings are unavailable.");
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
    const auto watched = std::exchange(runtime.watched_file, {});
    if (!problem.empty())
        runtime.pending.push_back(problem);
    if (runtime.recordings) {
        runtime.opponents = std::move(runtime.recordings);
        runtime.in_multiplayer = true;
        runtime.pending.emplace_back(
            "Multiplayer screen " + std::string(runtime.opponents->current())
        );
        runtime.oa_screens->open_menu("selectgame");
    } else {
        if (!open_main_menu(runtime, runtime.script.earlier_menu))
            return false;
        if (watched.empty())
            return true;
    }
    static_cast<void>(runtime.oa_screens->open_recordings(watched, std::move(problem)));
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
    runtime.oa_screens->open_menu(battle_screens::playback_name());
    return compose_menu(runtime) && draw_pointer(runtime);
}

} // namespace runtime_calls

} // namespace oa::kingdoms::app
