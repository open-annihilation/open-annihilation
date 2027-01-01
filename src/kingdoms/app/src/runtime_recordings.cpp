// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Recorded games: what the Library lists of one, readying and watching it, the
// playback menu, and stopping a recording that plays.

#include "match_setup.hpp"
#include "recording_keyframes.hpp"
#include "runtime_calls.hpp"

#include "match_setup.hpp"
#include "oa/app/content/map_packs.hpp"
#include "oa/data/languages/interface_text.hpp"
#include "oa/kingdoms/core/net.h"
#include "oa/kingdoms/data/languages.hpp"
#include "oa/kingdoms/netgame/records/record_types.hpp"
#include "oa/kingdoms/netgame/records/setup_records.hpp"
#include "oa/kingdoms/session/recording/recording_each.hpp"

#include <cstring>
#include <map>
#include <system_error>

namespace oa::kingdoms::app {

namespace replay_shelf = oa::ui::replay_shelf;

namespace runtime_calls {

bool records_games(const Runtime& runtime) {
    if (!runtime.net_record.empty())
        return true;
    // A bench measures the battle, not the writing of a file of it.
    if (runtime.headless || runtime.live_bench)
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
    using data::languages::pack_wording;
    auto line = problem.empty()
                    ? oa::app::fill_map_message(
                          pack_wording("This game is being recorded as {name}."),
                          {{"name", oa::platform::path_to_utf8(file.stem())}}
                      )
                    : pack_wording("This game is not being recorded.") + (' ' + problem);
    runtime.pending.push_back(line);
    return line;
}

namespace {

/// The line about a battle that has ended. The file's name tells which.
/// @param incomplete the sentence before it, in the words of the place that shows it
std::string take_earlier_recording(Runtime& runtime, std::string_view incomplete) {
    auto line =
        std::string(incomplete) + ' ' + std::exchange(runtime.earlier_recording, std::string{});
    runtime.pending.push_back(line);
    return line;
}

} // namespace

void follow_recording(Runtime& runtime) {
    if (!runtime.showing_battle || !runtime.battle || !runtime.battle->state)
        return;
    auto& state = *runtime.battle->state;
    // A list of no lines shows nothing. The box over the menu tells it then.
    if (state.options.max_text_lines == 0)
        return;
    const auto announce = [&state](const std::string& line) {
        leader_board_hooks(state).announce(&state, line.c_str());
    };
    if (!runtime.earlier_recording.empty())
        announce(take_earlier_recording(
            runtime, data::languages::pack_wording("The recording is incomplete.")
        ));
    if (runtime.recording_lost)
        return;
    std::string problem;
    if (runtime.lan)
        problem = runtime.lan->recording_problem();
    else if (state.recorder)
        problem = state.recorder->problem();
    if (problem.empty())
        return;
    runtime.recording_lost = true;
    announce(recording_notice(runtime, {}, problem));
}

void keep_lost_recording(Runtime& runtime, const std::string& problem) {
    if (!problem.empty() && !std::exchange(runtime.recording_lost, true))
        runtime.earlier_recording = problem;
}

void show_lost_recording(Runtime& runtime) {
    if (runtime.battle || runtime.earlier_recording.empty())
        return;
    const std::string before = runtime.oa_screens->screen_id();
    runtime.oa_screens->notice(
        "oa_box_recording_lost",
        std::string(oa::data::languages::interface_text("Recordings")),
        take_earlier_recording(
            runtime, oa::data::languages::interface_text("The recording is incomplete.")
        )
    );
    if (before != runtime.oa_screens->screen_id())
        runtime.pending.push_back("OA screen " + runtime.oa_screens->screen_line());
}

void end_recording(Runtime& runtime) {
    if (!runtime.battle || !runtime.battle->state || !runtime.battle->state->recorder)
        return;
    auto& state = *runtime.battle->state;
    state.recorder->finish(state.game.sim_tick);
    keep_lost_recording(runtime, state.recorder->problem());
}

void end_room(Runtime& runtime) {
    if (!runtime.lan)
        return;
    runtime.lan->leave();
    keep_lost_recording(runtime, runtime.lan->recording_problem());
    runtime.lan.reset();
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
    std::optional<uint32_t> from,
    std::shared_ptr<RecordingKeyframes> frames,
    const std::vector<uint8_t>* image
) {
    release_menu_pictures(runtime);
    auto battle = begin_played_battle(runtime, true);
    battle->recording_keyframes = armed_keyframes(std::move(frames));
    if (image != nullptr && !image->empty() && !open_keyframe_image(*battle, *image))
        return "The recording could not restore a kept moment.";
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
        battle->played_profile.get(),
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
    // A loaded moment's sample counter starts at zero. The simulation tick is
    // already that moment, so the catch-up must not list the opening units again.
    if (image != nullptr && !image->empty() && battle->state && battle->state->game.sim_tick > 0)
        battle->state->sampled = battle->state->game.sim_tick;
    battle->viewer = LiveBattle::ViewerClock{};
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
        if (oa::kingdoms::session::recorder::relay_log(*file)) {
            // Two copies of the game can be measuring their first export at the same time.
            replay_shelf::ExportJob scratch;
            scratch.folder = recordings / std::string(oa::data::replays::replays_folder_name);
            scratch.extension = oa::kingdoms::session::recorder::extension;
            failed =
                replay_shelf::reserve_export_name(scratch, "export-" + std::to_string(generation));
            if (!failed) {
                const auto made = oa::kingdoms::session::recorder::import_relay_log(
                    *file, OA_ENGINE_VERSION, scratch.partial
                );
                held.why = made.problem;
                if (made.past_limit.limit != 0) {
                    held.refusal = made.problem;
                    held.refused_size = made.past_limit.size;
                    held.refused_limit = made.past_limit.limit;
                }
                if (held.why.empty())
                    held.oademo_bytes = std::filesystem::file_size(made.file, failed);
                std::error_code left;
                std::filesystem::remove(scratch.partial, left);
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
    if (oa::kingdoms::session::recorder::relay_log(*file)) {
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

/// The same name, ignoring the case of letters.
bool same_player(std::string_view left, std::string_view right) {
    if (left.size() != right.size())
        return false;
    for (std::size_t i = 0; i < left.size(); ++i) {
        const auto fold = [](unsigned char letter) {
            return letter >= 'A' && letter <= 'Z' ? static_cast<unsigned char>(letter - 'A' + 'a')
                                                  : letter;
        };
        if (fold(static_cast<unsigned char>(left[i])) != fold(static_cast<unsigned char>(right[i])))
            return false;
    }
    return true;
}

/// Paints each listed player with the colour the file gave that name before the battle.
///
/// The walk stops at the first record of a later tick, so a long game is not read through.
void paint_recorded_colours(const std::filesystem::path& file, oa::data::replays::Replay& replay) {
    if (replay.players.empty())
        return;
    namespace recording = oa::kingdoms::session::recording;
    namespace records = oa::kingdoms::netgame::records;
    constexpr uint8_t playing = 1;
    std::map<uint32_t, int32_t> colour_of;
    const auto read = recording::each_record(file, [&](const recording::Record& record) {
        if (record.tick > 0)
            return false;
        if (record.bytes.empty())
            return true;
        const uint8_t type = record.bytes.front();
        if (type == records::record_type::player_setup &&
            record.bytes.size() == sizeof(records::wire::PlayerSetup)) {
            records::wire::PlayerSetup setup{};
            std::memcpy(&setup, record.bytes.data(), sizeof setup);
            if (setup.info.lobby_role != playing &&
                setup.info.lobby_role != OA_KINGDOMS_NET_ROLE_NO_LOBBY)
                return true;
            if (setup.info.colour <= 9)
                colour_of[record.sender] = setup.info.colour;
        } else if (
            type == records::record_type::colour_reply && record.bytes.size() == 2 &&
            record.bytes[1] <= 9
        ) {
            colour_of[record.sender] = record.bytes[1];
        }
        return true;
    });
    for (auto& player : replay.players) {
        for (const auto& named : read.named) {
            if (!same_player(player.name, named.name))
                continue;
            const auto found = colour_of.find(named.id);
            if (found == colour_of.end())
                continue;
            player.colour = found->second;
            break;
        }
    }
}

} // namespace

replay_shelf::ExportMaker recording_export() {
    static constexpr oa::ui::library::ExportKind kinds[]{
        {oa::ui::library::ExportFormat::oademo, oa::kingdoms::session::recorder::extension},
    };
    return {measure_recording, measure_recording, write_recording, kinds};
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
        replay.refused_size = read.past_limit.size;
        replay.refused_limit = read.past_limit.limit;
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
    paint_recorded_colours(file, replay);
    return true;
}

std::string watch_recording(
    Runtime& runtime,
    const std::filesystem::path& path,
    std::optional<uint32_t> from,
    oa::kingdoms::session::recording::PastLimit& past_limit
) {
    past_limit = {};
    if (!runtime.store)
        return "Playback is unavailable.";
    auto file = path;
    if (oa::kingdoms::session::recorder::relay_log(path)) {
        auto made = oa::kingdoms::session::recorder::import_relay_log(path, OA_ENGINE_VERSION);
        if (!made.problem.empty()) {
            past_limit = made.past_limit;
            return made.problem;
        }
        if (made.logs != 0)
            runtime.pending.push_back(
                "Imported " + std::to_string(made.logs) + " relay logs into " +
                oa::platform::path_to_utf8(made.file.filename()) + "."
            );
        file = std::move(made.file);
    }
    std::unique_ptr<oa::kingdoms::session::demo::Watch> watch;
    if (auto problem = ready_watch(runtime, file, watch); !problem.empty()) {
        past_limit = watch->past_limit;
        return problem;
    }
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
        std::make_shared<MenuInput>(runtime.panel_root, false, nullptr, runtime.sound.get());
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
