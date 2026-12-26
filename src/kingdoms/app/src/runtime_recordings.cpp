// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Recorded games: what the Library lists of one, readying and watching it, the
// playback menu, and stopping a recording that plays.

#include "runtime_calls.hpp"

#include <system_error>

namespace oa::kingdoms::app {

namespace replay_shelf = oa::ui::replay_shelf;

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

std::string start_watch(
    Runtime& runtime,
    std::unique_ptr<oa::kingdoms::session::demo::Watch> watch,
    std::optional<uint32_t> from
) {
    release_menu_pictures(runtime);
    auto battle = begin_battle(runtime.options, true, live_pace(runtime), runtime.ui_rules);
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
        options::battle_visuals(runtime.options),
        nullptr,
        packages_folder(runtime)
    );
    if (!report.empty())
        runtime.pending.push_back(std::move(report));
    if (!problem.empty())
        return problem;
    if (!runtime.match_completed)
        return "The recorded battle did not start.";
    if (from)
        watch_battle_from(*battle, *from);
    runtime.watch = std::move(watch);
    enter_battle(runtime, std::move(battle));
    runtime.oa_screens->open_menu(battle_parent(runtime));
    return {};
}

namespace {

/// Bytes of a recording copied before the export's dialog hears of them.
constexpr std::size_t export_piece_bytes = 256U * 1024U;

/// Tells whether a file is a log of Core Prime's relay.
///
/// @param file the recording
/// @return true when it is made into a recording first
bool relay_log(const std::filesystem::path& file) {
    return file.extension() == ".cgr1";
}

/// Reads the size of the file an export writes. A relay log is made into a
/// recording to learn it, in the folder the index is in, and that is removed.
///
/// @param exports the export
/// @param generation the measurement
/// @param recordings the Recordings folder
/// @param path the recording, below Recordings
/// @param title the name the file is given
/// @param timeline unused: these recordings carry none
/// @return the measurement
replay_shelf::MeasuredExport measure_recording(
    replay_shelf::Exports& exports,
    uint64_t generation,
    const std::filesystem::path& recordings,
    const std::string& path,
    const std::string& title,
    [[maybe_unused]] const std::string& timeline
) {
    replay_shelf::MeasuredExport measured;
    auto& held = measured.held;
    held.path = path;
    held.title = title;
    held.long_replay = true;
    std::error_code failed;
    if (const auto file = replay_shelf::replay_file(recordings, path)) {
        held.long_file = *file;
        if (relay_log(*file)) {
            const auto made = oa::kingdoms::session::recorder::import_relay_log(
                *file,
                OA_ENGINE_VERSION,
                recordings / std::string(oa::data::replays::replays_folder_name) /
                    ("export-" + std::to_string(generation) + ".tkd")
            );
            held.why = made.problem;
            if (held.why.empty()) {
                held.oademo_bytes = std::filesystem::file_size(made.file, failed);
                std::error_code left;
                std::filesystem::remove(made.file, left);
            }
        } else {
            held.oademo_bytes = std::filesystem::file_size(*file, failed);
        }
    } else {
        held.why = "the file could not be read";
    }
    if (failed) {
        held.oademo_bytes = 0;
        held.why = failed.message();
    }
    measured.cancelled = replay_shelf::export_stopped(exports, generation);
    held.ready = held.oademo_bytes > 0;
    held.unreadable = !held.ready;
    return measured;
}

/// Copies a recording to the export's file as it is, or makes a relay log's
/// recording there.
///
/// @param exports the export
/// @param generation the write
/// @param ask what to write and where
/// @return the file's record: `written` when the file is whole
replay_shelf::HeldExport write_recording(
    replay_shelf::Exports& exports, uint64_t generation, const replay_shelf::ExportAsk& ask
) {
    replay_shelf::HeldExport held;
    held.path = ask.paths.front();
    held.title = ask.titles.front();
    held.long_replay = true;
    held.unreadable = true;
    const auto file = replay_shelf::replay_file(ask.recordings, held.path);
    if (!file) {
        held.why = "the file could not be read";
        return held;
    }
    if (relay_log(*file)) {
        held.why =
            oa::kingdoms::session::recorder::import_relay_log(*file, OA_ENGINE_VERSION, ask.partial)
                .problem;
    } else {
        std::error_code failed;
        const uint64_t whole = std::filesystem::file_size(*file, failed);
        std::ifstream in(*file, std::ios::binary);
        std::ofstream out(ask.partial, std::ios::binary | std::ios::trunc);
        std::vector<char> piece(export_piece_bytes);
        uint64_t taken = 0;
        while (!failed && in && out && taken < whole &&
               !replay_shelf::export_stopped(exports, generation)) {
            in.read(piece.data(), static_cast<std::streamsize>(piece.size()));
            out.write(piece.data(), in.gcount());
            taken += static_cast<uint64_t>(in.gcount());
            replay_shelf::note_export_bytes(exports, generation, taken, whole);
        }
        out.close();
        if (!out)
            held.why = "the file could not be written";
        else if (failed || taken != whole)
            held.why = "the file could not be read";
    }
    if (replay_shelf::export_stopped(exports, generation))
        held.why = "the export was stopped";
    held.written = held.ready = held.why.empty();
    held.unreadable = !held.written;
    return held;
}

} // namespace

replay_shelf::ExportMaker recording_export() {
    return {
        measure_recording,
        measure_recording,
        write_recording,
        oa::kingdoms::session::recorder::extension
    };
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

std::string
watch_recording(Runtime& runtime, const std::filesystem::path& path, std::optional<uint32_t> from) {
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
    if (auto problem = start_watch(runtime, std::move(watch), from); !problem.empty())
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
    std::optional<WatchedPlace> place;
    if (runtime.battle) {
        runtime.pending.push_back(watched_units(*runtime.battle));
        place = watched_place(*runtime.battle);
    }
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
    // A recording that stopped by itself would stop there again.
    if (!problem.empty())
        runtime.pending.push_back(problem);
    else if (place && !watched.empty())
        runtime.oa_screens->left_recording(watched, *place);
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
