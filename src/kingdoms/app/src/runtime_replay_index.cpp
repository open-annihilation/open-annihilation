// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Notes a watched Kingdoms battle into the shared timeline, and starts the
// same hidden pass the shelf uses for a recording that has none yet.

#include "runtime_replay_index.hpp"

#include "match_setup.hpp"
#include "runtime.hpp"

#include "oa/app/shell/user_folder.hpp"
#include "oa/data/replays/replays.hpp"
#include "oa/formats/oademo/timeline_index.hpp"
#include "oa/formats/tdf.hpp"
#include "oa/kingdoms/session/recorder.hpp"
#include "oa/kingdoms/session/recording.hpp"
#include "oa/platform/files.hpp"
#include "oa/platform/preferences.hpp"
#include "oa/ui/library/library.hpp"
#include "oa/ui/replay_shelf/replay_shelf.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

#if defined(OA_PROCESS_SPAWNING) && OA_PROCESS_SPAWNING && !defined(__ANDROID__)
#include "oa/app/replay_index/pass.hpp"
#include "oa/app/replay_index/pump.hpp"
#endif

namespace oa::kingdoms::app {
namespace {

namespace fs = std::filesystem;
namespace oademo = oa::formats::oademo;
namespace recording = oa::kingdoms::session::recording;
namespace recorder = oa::kingdoms::session::recorder;
namespace replay_data = oa::data::replays;

/// One live unit, kept so a later tick can say where it was lost.
struct SeenUnit {
    int32_t x{};
    int32_t z{};
    uint8_t seat{};
    bool monarch{};
    bool building{};
    uint32_t health{};
};

/// What the pass has seen. One battle is noted at a time.
struct Note {
    bool armed{};
    bool seen{};
    bool latched{};
    oademo::ResultBy by{oademo::ResultBy::none};
    uint32_t length{};
    uint32_t bucket{};
    uint32_t last_sample{~0U}; ///< the tick a period sample was last stored on
    std::chrono::steady_clock::time_point began{};
    std::string source{};
    std::vector<int> winners{};
    std::array<uint32_t, OA_KINGDOMS_PLAYER_COUNT> monarch_deaths{};
    std::array<bool, OA_KINGDOMS_PLAYER_COUNT> defeated{};
    std::unordered_map<std::size_t, SeenUnit> previous{};
    oademo::TimelineIndex index{};
};

Note noted{};

/// Prints one failure of the pass. The line starts with the words the shelf
/// reads back.
///
/// @param reason what went wrong, on one line
void say_index_failure(std::string_view reason) {
    std::cerr << "open-annihilation: replay index: " << reason << '\n';
}

/// The lower-case extension, including the dot.
///
/// @param file the path
/// @return the extension, or empty
std::string lower_extension(const fs::path& file) {
    std::string extension = oa::platform::path_to_utf8(file.extension());
    for (char& letter : extension)
        letter = static_cast<char>(std::tolower(static_cast<unsigned char>(letter)));
    return extension;
}

/// The seat's name, up to the first zero.
///
/// @param raw the seat's name bytes
/// @return the name
std::string seat_name(const char* raw) {
    const char* end = std::find(raw, raw + OA_KINGDOMS_PLAYER_NAME_BYTES, '\0');
    return std::string(raw, end);
}

/// Map pixel across, from a unit's world position.
///
/// @param unit the unit
/// @return the column
int32_t picture_x(const KingdomsUnit& unit) {
    return unit.pos_x >> 16;
}

/// Map pixel down the picture, from a unit's world position.
///
/// @param unit the unit
/// @return the row
int32_t picture_z(const KingdomsUnit& unit) {
    return (unit.pos_z - unit.pos_y / 2) >> 16;
}

/// Adds a marker unless that kind already holds its limit.
///
/// @param marker the marker
void push_marker(oademo::IndexMarker marker) {
    std::size_t count = 0;
    for (const oademo::IndexMarker& held : noted.index.markers)
        if (held.kind == marker.kind)
            ++count;
    if (count >= oademo::most_markers_of_a_kind) {
        ++noted.index.markers_omitted;
        return;
    }
    noted.index.markers.push_back(std::move(marker));
}

/// Grows a series so its next sample lines up with the others.
///
/// @param series the series
/// @param count samples already stored
void pad_series(oademo::IndexSeries& series, std::size_t count) {
    if (series.kills.size() < count)
        series.kills.resize(count);
    if (series.losses.size() < count)
        series.losses.resize(count);
    if (series.commanders_lost.size() < count)
        series.commanders_lost.resize(count);
    if (series.units.size() < count)
        series.units.resize(count);
    if (series.metal.size() < count)
        series.metal.resize(count);
    if (series.energy.size() < count)
        series.energy.resize(count);
}

/// The series of one player, made when this is the first sample that names them.
///
/// @param player the player's number
/// @return the series
oademo::IndexSeries& series_for(int player) {
    for (oademo::IndexSeries& series : noted.index.totals)
        if (series.player == player)
            return series;
    noted.index.totals.push_back({});
    noted.index.totals.back().player = player;
    return noted.index.totals.back();
}

/// Keeps one occupied seat's latest totals.
///
/// @param seat the seat's number
/// @param player the seat
/// @param units units of that seat still alive
void remember_player(int seat, const KingdomsPlayer& player, uint32_t units) {
    oademo::IndexPlayer* found = nullptr;
    for (oademo::IndexPlayer& one : noted.index.players) {
        if (one.number == seat)
            found = &one;
    }
    if (found == nullptr) {
        noted.index.players.push_back({});
        found = &noted.index.players.back();
        found->number = seat;
    }
    found->name = seat_name(player.name);
    found->watcher = false;
    found->final.kills = player.kills;
    found->final.losses = player.losses;
    found->final.commanders_lost = noted.monarch_deaths[static_cast<std::size_t>(seat)];
    found->final.units = units;
    found->final.metal = 0;
    found->final.energy = 0;
}

/// A seat whose recorded stream ends on this tick. The departure list is read
/// in place: taking the next departure would consume it.
///
/// @param setup the match
/// @param seat the seat's number
/// @param tick the tick
/// @return true when that seat leaves on this tick
bool left_on_tick(const Setup& setup, int seat, uint32_t tick) {
    if (!setup.recorded)
        return false;
    for (const auto& left : setup.recorded->watch().departures) {
        if (left.tick == tick && static_cast<int>(left.seat) + 1 == seat)
            return true;
    }
    return false;
}

/// True once that seat has left on this tick or earlier.
///
/// @param setup the match
/// @param seat the seat's number
/// @param tick the tick
/// @return true when the departure is already past
bool gone_by(const Setup& setup, int seat, uint32_t tick) {
    if (!setup.recorded)
        return false;
    for (const auto& left : setup.recorded->watch().departures) {
        if (static_cast<int>(left.seat) + 1 == seat && left.tick <= tick)
            return true;
    }
    return false;
}

/// True when the file holds that seat's own stream. A seat with no stream is
/// one this recording cannot show. The watcher's seat is not one of these.
///
/// @param setup the match
/// @param seat the seat's number
/// @return true when the file carried that seat
bool stream_shown(const Setup& setup, int seat) {
    if (!setup.recorded)
        return true;
    const auto& seats = setup.recorded->watch().seats;
    const int index = seat - 1;
    if (index < 0 || static_cast<std::size_t>(index) >= seats.size())
        return false;
    return seats[static_cast<std::size_t>(index)].last_tick != 0;
}

/// The unit is the side's monarch: the commander capability, or the name the
/// side gives its commander. A unit still being built is not that commander yet.
///
/// @param setup the match
/// @param unit the unit
/// @param def its definition
/// @return true when this is the monarch
bool is_monarch(const Setup& setup, const KingdomsUnit& unit, const KingdomsUnitDef& def) {
    if ((def.capability_flags & OA_KINGDOMS_CAP_COMMANDER) != 0)
        return true;
    if (unit.build_remaining != 0.f)
        return false;
    if (unit.seat_byte == 0 || unit.seat_byte >= OA_KINGDOMS_PLAYER_COUNT)
        return false;
    const oa_ref32 ref = setup.game.players[unit.seat_byte].player_info;
    if (ref == 0 || ref > OA_KINGDOMS_PLAYER_RECORD_COUNT)
        return false;
    const uint8_t side = setup.info[ref - 1].side;
    if (side >= OA_KINGDOMS_SIDE_SLOT_COUNT)
        return false;
    const char* commander = setup.game.sides[side].commander;
    if (commander[0] == '\0')
        return false;
    return oa::formats::tdf::compare_nocase(def.unitname, commander) == 0;
}

/// The campaign list, asked the same way a live battle asks it.
bool campaign_lists_passed(void* context, goals::Controller&) {
    auto& state = *static_cast<Setup*>(context);
    return outcome::sim_end_list_all_pass(state.end.lists, state.game, state.end_hooks) != 0;
}

/// Whether that seat has won, by the match's own end check. The watcher's seat
/// is put back before this returns: the check reads the local seat.
///
/// @param setup the match
/// @param seat the seat to ask
/// @return true when the match says that seat has won
bool seat_has_won(Setup& setup, int seat) {
    struct Restore {
        KingdomsGame& game;
        uint8_t saved;

        ~Restore() { game.local_seat = saved; }
    } restore{setup.game, setup.game.local_seat};

    setup.game.local_seat = static_cast<uint8_t>(seat);
    auto& victory = current_victory(setup);
    const auto seats = victory_seats(setup);
    goals::Hooks hooks{};
    hooks.context = &setup;
    hooks.campaign_victory = campaign_lists_passed;
    const bool won =
        goals::sim_handle_game_end_check(victory, setup.selected.header, setup.game, seats, hooks);
    static_cast<void>(restore);
    return won;
}

/// Latches who won from the match. A scripted end is the mission's result and
/// is not also asked as a skirmish. The one case this file decides itself is a
/// side the recording cannot show: every seat whose stream is in the file has
/// left or been defeated, and the match has not named a winner, so the seats
/// with no stream are who remains.
///
/// @param setup the match after this tick
void ask_who_won(const Setup& setup) {
    if (noted.latched)
        return;
    Setup& asked = const_cast<Setup&>(setup);
    // The check writes the objective flags from the mission lists. That is
    // what the match does when it is asked.
    const goals::Controller& victory = current_victory(asked);
    if (victory.scripted != 0) {
        noted.latched = true;
        noted.by = oademo::ResultBy::mission;
        noted.winners.clear();
        if (victory.won == 0)
            return;
        const int watcher = setup.game.local_seat;
        for (int seat = 1; seat < OA_KINGDOMS_PLAYER_COUNT; ++seat) {
            const KingdomsPlayer& player = setup.game.players[seat];
            if (seat == watcher || player.occupied == 0 || player.defeated != 0)
                continue;
            noted.winners.push_back(seat);
        }
        return;
    }
    std::vector<int> winners;
    const int watcher = setup.game.local_seat;
    for (int seat = 1; seat < OA_KINGDOMS_PLAYER_COUNT; ++seat) {
        const KingdomsPlayer& player = setup.game.players[seat];
        if (seat == watcher || player.occupied == 0 || player.defeated != 0)
            continue;
        if (seat_has_won(asked, seat))
            winners.push_back(seat);
    }
    if (!winners.empty()) {
        noted.latched = true;
        noted.by = oademo::ResultBy::commanders;
        noted.winners = std::move(winners);
        return;
    }
    bool shown_remains = false;
    std::vector<int> unseen;
    const uint32_t tick = setup.game.sim_tick;
    for (int seat = 1; seat < OA_KINGDOMS_PLAYER_COUNT; ++seat) {
        const KingdomsPlayer& player = setup.game.players[seat];
        if (seat == watcher || player.occupied == 0 || player.defeated != 0)
            continue;
        if (!stream_shown(setup, seat)) {
            unseen.push_back(seat);
            continue;
        }
        if (!gone_by(setup, seat, tick))
            shown_remains = true;
    }
    if (!shown_remains && !unseen.empty()) {
        noted.latched = true;
        noted.by = oademo::ResultBy::commanders;
        noted.winners = std::move(unseen);
    }
}

/// Notes one tick of a watched battle: losses, a monarch lost, and who the
/// match says has won.
///
/// @param context unused; the note is the one pass in this run
/// @param setup the match after this tick's records
void note_index_tick(void* context, const Setup& setup) {
    static_cast<void>(context);
    if (!noted.armed)
        return;
    const KingdomsUnitDef* defs = setup.env.defs;
    const int32_t def_count = setup.env.def_count;
    std::unordered_map<std::size_t, SeenUnit> current;
    std::array<uint32_t, OA_KINGDOMS_PLAYER_COUNT> alive{};
    for (std::size_t index = 0; index < setup.slots.size(); ++index) {
        const KingdomsUnit& unit = setup.slots[index];
        const bool living = (unit.flags & OA_KINGDOMS_UNIT_ALIVE) != 0 &&
                            (unit.flags & OA_KINGDOMS_UNIT_DYING) == 0 && unit.seat_byte >= 1 &&
                            unit.seat_byte < OA_KINGDOMS_PLAYER_COUNT;
        if (!living)
            continue;
        SeenUnit seen;
        seen.x = picture_x(unit);
        seen.z = picture_z(unit);
        seen.seat = unit.seat_byte;
        seen.health = unit.health > 0 ? static_cast<uint32_t>(unit.health) : 0U;
        if (defs != nullptr && unit.type_index < def_count) {
            const KingdomsUnitDef& def = defs[unit.type_index];
            seen.monarch = is_monarch(setup, unit, def);
            seen.building = def.bmcode != 1;
        }
        ++alive[seen.seat];
        current.emplace(index, seen);
    }
    if (noted.seen) {
        const uint32_t tick = setup.game.sim_tick;
        for (const auto& [index, was] : noted.previous) {
            if (current.contains(index))
                continue;
            // A departure wipes every unit of that seat. That is the player
            // leaving, not a fight and not a loss of the monarch.
            if (left_on_tick(setup, was.seat, tick))
                continue;
            oademo::BattleEvent event;
            event.tick = tick;
            event.kind =
                was.building ? oademo::BattleKind::building_lost : oademo::BattleKind::unit_lost;
            event.x = was.x;
            event.z = was.z;
            event.player = was.seat;
            event.health = was.health;
            noted.index.events.push_back(event);
            if (!was.monarch)
                continue;
            oademo::IndexMarker marker;
            marker.tick = tick;
            marker.kind = oademo::MarkerKind::commander_death;
            marker.player = was.seat;
            if (index < setup.slots.size()) {
                const uint8_t credit = setup.slots[index].credit_seat;
                if (credit >= 1 && credit < OA_KINGDOMS_PLAYER_COUNT && credit != was.seat)
                    marker.other = credit;
            }
            push_marker(std::move(marker));
            ++noted.monarch_deaths[was.seat];
        }
        for (int seat = 1; seat < OA_KINGDOMS_PLAYER_COUNT; ++seat) {
            const KingdomsPlayer& player = setup.game.players[seat];
            const bool gone = player.occupied != 0 && player.defeated != 0;
            if (!gone || noted.defeated[static_cast<std::size_t>(seat)])
                continue;
            oademo::IndexMarker marker;
            marker.tick = tick;
            marker.kind = oademo::MarkerKind::player_defeated;
            marker.player = seat;
            push_marker(std::move(marker));
        }
    }
    const uint32_t tick = setup.game.sim_tick;
    if ((!noted.seen || tick % oademo::index_period_ticks == 0) && noted.last_sample != tick) {
        noted.last_sample = tick;
        const std::size_t have = noted.index.damage.size();
        for (int seat = 1; seat < OA_KINGDOMS_PLAYER_COUNT; ++seat) {
            const KingdomsPlayer& player = setup.game.players[seat];
            if (player.occupied == 0)
                continue;
            oademo::IndexSeries& series = series_for(seat);
            pad_series(series, have);
            series.kills.push_back(player.kills);
            series.losses.push_back(player.losses);
            series.commanders_lost.push_back(noted.monarch_deaths[static_cast<std::size_t>(seat)]);
            series.units.push_back(alive[static_cast<std::size_t>(seat)]);
            series.metal.push_back(0);
            series.energy.push_back(0);
        }
        noted.index.damage.push_back(0);
    }
    for (int seat = 1; seat < OA_KINGDOMS_PLAYER_COUNT; ++seat) {
        const KingdomsPlayer& player = setup.game.players[seat];
        noted.defeated[static_cast<std::size_t>(seat)] =
            player.occupied != 0 && player.defeated != 0;
        if (player.occupied != 0)
            remember_player(seat, player, alive[static_cast<std::size_t>(seat)]);
    }
    ask_who_won(setup);
    noted.previous = std::move(current);
    noted.seen = true;
    const uint32_t bucket = tick / 1000U;
    if (bucket != noted.bucket && tick != 0) {
        noted.bucket = bucket;
        uint32_t percent = noted.length == 0 ? 0U : tick * 100U / noted.length;
        if (percent > 99U)
            percent = 99U;
        if (percent > 0U) {
            std::printf("replay index: progress %u\n", percent);
            std::fflush(stdout);
        }
    }
}

/// Imports a relay log and reads the recording's last tick.
///
/// @param log the relay log
/// @param output the timeline's file; the recording is made in its folder
/// @param[out] play the imported recording
/// @param[out] end its last tick
/// @return an exit code when it cannot be played, or nothing
std::optional<int>
import_for_index(const fs::path& log, const fs::path& output, fs::path& play, uint32_t& end) {
    // A pass the player did not ask for leaves nothing in the Recordings folder.
    // Without `into`, the recording is made, or found, beside the log.
    fs::path into;
    std::error_code failed;
    fs::path beside = log;
    beside.replace_extension(".tkd");
    if (fs::absolute(output, failed).parent_path() != fs::absolute(log, failed).parent_path() &&
        !fs::is_regular_file(beside, failed)) {
        into = output;
        into.replace_extension(".tkd");
    }
    const recorder::Import imported = recorder::import_relay_log(log, OA_ENGINE_VERSION, into);
    if (!imported.problem.empty() || imported.file.empty()) {
        say_index_failure(
            imported.problem.empty() ? "The recording could not be imported." : imported.problem
        );
        return 1;
    }
    recording::Summary summary;
    if (!recording::summarise_game(imported.file, summary) || summary.end_tick == 0) {
        say_index_failure(
            summary.refusal.empty() ? "The recording was cut short." : summary.refusal
        );
        return 1;
    }
    play = imported.file;
    end = summary.end_tick;
    return std::nullopt;
}

/// Reads a recorded game's last tick. A file that is a relay log is imported.
///
/// @param file the file
/// @param output the timeline's file
/// @param[out] play the file to watch
/// @param[out] end its last tick
/// @return an exit code when it cannot be played, or nothing
std::optional<int>
read_for_index(const fs::path& file, const fs::path& output, fs::path& play, uint32_t& end) {
    const recording::Read read = recording::read_file(file);
    if (read.kind == recording::Kind::relay)
        return import_for_index(file, output, play, end);
    if (read.kind != recording::Kind::game || read.last_tick == 0 || !read.problem.empty()) {
        say_index_failure(read.problem.empty() ? "The recording could not be read." : read.problem);
        return 1;
    }
    play = file;
    end = read.last_tick;
    return std::nullopt;
}

/// Writes the timeline text. The parent folder is made when it is missing.
///
/// @param file where to write
/// @param text the timeline
/// @return why it was not written; empty when it was
std::string write_text(const fs::path& file, std::string_view text) {
    std::error_code failed;
    if (!file.parent_path().empty())
        fs::create_directories(file.parent_path(), failed);
    std::ofstream out(file, std::ios::binary | std::ios::trunc);
    out.write(text.data(), static_cast<std::streamsize>(text.size()));
    if (!out)
        return "The timeline could not be written.";
    return {};
}

/// How a stored result reads for one player.
///
/// @param number the player's number
/// @param winners who won
/// @return won, lost, or none
oa::ui::library::RecordedResult result_for(int number, const std::vector<int>& winners) {
    if (winners.empty())
        return oa::ui::library::RecordedResult::none;
    for (int winner : winners)
        if (winner == number)
            return oa::ui::library::RecordedResult::won;
    return oa::ui::library::RecordedResult::lost;
}

#if defined(OA_PROCESS_SPAWNING) && OA_PROCESS_SPAWNING && !defined(__ANDROID__)

/// The one pass this shelf has running.
oa::app::replay_index::IndexJob shelf_job{};

/// What this shelf tells the shared pump.
struct ShelfDrive {
    oa::ui::replay_shelf::Shelf* shelf{};
    const oa::ui::library::Library* model{};
    const Runtime* runtime{};
};

/// The mod folder the pass should play, or empty when this run's mod is another.
///
/// @param replay the recording
/// @param runtime this run
/// @return the folder
fs::path mod_for_pass(const replay_data::Replay& replay, const Runtime& runtime) {
    if (runtime.mod_folder.empty())
        return {};
    if (replay.mod_id.empty() && replay.mod_name.empty())
        return runtime.mod_folder;
    const std::string filename = oa::platform::path_to_utf8(runtime.mod_folder.filename());
    if (filename == replay.mod_id || filename == replay.mod_name)
        return runtime.mod_folder;
    return {};
}

/// True when the row still needs a pass. A refusal is skipped until it is cleared.
bool row_needs_index(const replay_data::Replay& replay) {
    if (replay_data::damaged(replay) || replay.read_stamp.has_value())
        return false;
    return !replay.timeline.has_value() || oademo::timeline_wants_events(*replay.timeline);
}

/// The selected recording when it still needs a timeline, otherwise the first.
std::string shelf_next_path(void* context) {
    auto& drive = *static_cast<ShelfDrive*>(context);
    const replay_data::Replay* chosen = nullptr;
    if (drive.model->replays.selected) {
        for (const replay_data::Replay& replay : drive.shelf->index.replays) {
            if (replay.path == *drive.model->replays.selected && row_needs_index(replay))
                chosen = &replay;
        }
    }
    if (chosen == nullptr) {
        for (const replay_data::Replay& replay : drive.shelf->index.replays) {
            if (row_needs_index(replay)) {
                chosen = &replay;
                break;
            }
        }
    }
    return chosen != nullptr ? chosen->path : std::string{};
}

/// Names the file, this run's mod when it is the recording's, and the game.
bool shelf_prepare(void* context, const std::string& path, oa::app::IndexPassRequest& request) {
    auto& drive = *static_cast<ShelfDrive*>(context);
    const fs::path recordings =
        drive.runtime->user_folder / std::string(oa::app::recordings_folder_name);
    std::error_code failed;
    fs::path absolute = fs::absolute(recordings / fs::path(path), failed);
    request.recording = failed ? recordings / fs::path(path) : std::move(absolute);
    for (const replay_data::Replay& replay : drive.shelf->index.replays) {
        if (replay.path != path)
            continue;
        request.mod_folder = mod_for_pass(replay, *drive.runtime);
        break;
    }
    request.game = "kingdoms";
    return true;
}

/// Removes the recording a pass made of a relay log in its scratch folder.
void drop_pass_import() {
    if (shelf_job.scratch.empty())
        return;
    std::error_code failed;
    fs::remove(shelf_job.scratch / "out.tkd", failed);
}

void shelf_stopped(void*, int) {
    drop_pass_import();
}

/// Stores the timeline on the row and in the index.
bool shelf_store_text(void* context, const std::string& path, std::string text) {
    drop_pass_import();
    auto& drive = *static_cast<ShelfDrive*>(context);
    const fs::path recordings =
        drive.runtime->user_folder / std::string(oa::app::recordings_folder_name);
    bool stored = false;
    for (replay_data::Replay& replay : drive.shelf->index.replays) {
        if (replay.path != path)
            continue;
        replay.timeline = std::move(text);
        replay.read_stamp.reset();
        stored = true;
        break;
    }
    if (stored)
        static_cast<void>(replay_data::save_index(recordings, drive.shelf->index));
    return stored;
}

/// Remembers that a pass could not read the file. An empty timeline is not stored.
bool shelf_store_refusal(void* context, const std::string& path) {
    drop_pass_import();
    auto& drive = *static_cast<ShelfDrive*>(context);
    const fs::path recordings =
        drive.runtime->user_folder / std::string(oa::app::recordings_folder_name);
    bool stored = false;
    for (replay_data::Replay& replay : drive.shelf->index.replays) {
        if (replay.path != path)
            continue;
        replay.read_stamp = std::string{};
        stored = true;
        break;
    }
    if (stored)
        static_cast<void>(replay_data::save_index(recordings, drive.shelf->index));
    return stored;
}

void shelf_log(void*, std::string_view line) {
    oa::ui::replay_shelf::log(line);
}

#endif

} // namespace

std::optional<int> prepare_replay_index(Launch& launch) {
    if (launch.replay_index.empty())
        return std::nullopt;
    if (launch.replay_output.empty()) {
        say_index_failure("Kingdoms takes --replay-index with --output.");
        return 2;
    }
    const fs::path asked = launch.replay_index;
    const std::string extension = lower_extension(asked);
    fs::path play = asked;
    uint32_t end = 0;
    if (extension == ".cgr1" || recorder::relay_log(asked)) {
        if (const std::optional<int> failed =
                import_for_index(asked, launch.replay_output, play, end))
            return failed;
    } else if (extension == ".tkd") {
        recording::Summary summary;
        if (recording::summarise_game(asked, summary) && !summary.refusal.empty()) {
            say_index_failure(summary.refusal);
            return 1;
        }
        // A capture's recording has no end chunk. The last record is how far
        // it was played, which is the length a watcher is given.
        if (summary.end_tick != 0)
            end = summary.end_tick;
        else if (
            const std::optional<int> failed = read_for_index(asked, launch.replay_output, play, end)
        )
            return failed;
    } else if (
        const std::optional<int> failed = read_for_index(asked, launch.replay_output, play, end)
    ) {
        return failed;
    }
    if (end == 0) {
        say_index_failure("The recording was cut short.");
        return 1;
    }
    launch.play_demo = std::move(play);
    launch.match_ticks = end;
    launch.headless = true;
    launch.skip_intro = true;
    launch.mute = true;
    return std::nullopt;
}

void arm_replay_index(Runtime& runtime) {
    noted = {};
    noted.armed = true;
    noted.length = runtime.watch ? runtime.watch->last_tick : 0U;
    noted.began = std::chrono::steady_clock::now();
    const fs::path& asked = runtime.launch != nullptr && !runtime.launch->replay_index.empty()
                                ? runtime.launch->replay_index
                                : runtime.play_demo;
    noted.source = oa::platform::path_to_utf8(asked);
    noted.index.events_recorded = true;
    runtime.ground.note_tick = note_index_tick;
    runtime.ground.note_tick_context = &noted;
    std::printf("replay index: replaying %s from tick %u\n", noted.source.c_str(), 0U);
    std::fflush(stdout);
}

std::string write_replay_index(Runtime& runtime) {
    if (!noted.armed)
        return "The index pass was not started.";
    if (runtime.launch == nullptr || runtime.launch->replay_output.empty())
        return "The timeline was not named.";
    oademo::TimelineIndex& index = noted.index;
    index.version = oademo::timeline_version;
    index.events_recorded = true;
    index.length_ticks = runtime.watch ? runtime.watch->last_tick : noted.length;
    index.ended_tick = index.length_ticks;
    index.period_ticks = oademo::index_period_ticks;
    index.result.winners = noted.winners;
    index.result.by = noted.latched ? noted.by : oademo::ResultBy::none;
    index.verdict.finished = runtime.match_completed;
    index.verdict.clean = runtime.match_completed;
    index.verdict.paced = runtime.match_completed;
    index.verdict.errors = 0;
    if (noted.latched) {
        index.ended = oademo::IndexEnd::finished;
    } else {
        index.ended = oademo::IndexEnd::cut;
        if (runtime.watch) {
            for (const auto& left : runtime.watch->departures) {
                if (left.tick == index.length_ticks)
                    index.ended = oademo::IndexEnd::left;
            }
        }
    }
    if (runtime.watch) {
        for (const auto& left : runtime.watch->departures) {
            oademo::IndexMarker marker;
            marker.tick = left.tick;
            marker.kind = oademo::MarkerKind::player_left;
            marker.player = static_cast<int>(left.seat) + 1;
            push_marker(std::move(marker));
        }
    }
    oademo::IndexMarker start;
    start.tick = 0;
    start.kind = oademo::MarkerKind::start;
    push_marker(std::move(start));
    oademo::IndexMarker end;
    end.tick = index.length_ticks;
    end.kind = oademo::MarkerKind::end;
    push_marker(std::move(end));
    std::stable_sort(
        index.markers.begin(),
        index.markers.end(),
        [](const oademo::IndexMarker& left, const oademo::IndexMarker& right) {
            return left.tick < right.tick;
        }
    );
    if (index.events.size() > oademo::most_battle_events) {
        std::vector<oademo::BattleEvent> kept;
        kept.reserve(oademo::most_battle_events);
        const std::size_t size = index.events.size();
        for (std::size_t place = 0; place < oademo::most_battle_events; ++place)
            kept.push_back(index.events[place * size / oademo::most_battle_events]);
        index.events = std::move(kept);
    }
    const std::string text = oademo::timeline_index_text(index);
    const fs::path output = runtime.launch->replay_output;
    if (const std::string failed = write_text(output, text); !failed.empty())
        return failed;
    const double seconds =
        std::chrono::duration<double>(std::chrono::steady_clock::now() - noted.began).count();
    std::printf(
        "replay index: replayed ticks %u to %u (%s, %u errors), ended %s, in %.1f s; %zu "
        "events, %zu samples\n",
        0U,
        index.length_ticks,
        index.verdict.errors == 0 ? "clean" : "damaged",
        index.verdict.errors,
        std::string(oademo::index_end_name(index.ended)).c_str(),
        seconds,
        index.events.size(),
        index.damage.size()
    );
    std::printf(
        "replay index: wrote %s: %zu markers, %zu players\n",
        oa::platform::path_to_utf8(output).c_str(),
        index.markers.size(),
        index.players.size()
    );
    std::fflush(stdout);
    noted.armed = false;
    return {};
}

bool recording_index_spawns() noexcept {
#if defined(OA_PROCESS_SPAWNING) && OA_PROCESS_SPAWNING && !defined(__ANDROID__)
    return true;
#else
    return false;
#endif
}

oa::ui::replay_shelf::RowRead describe_recording_row(oa::ui::library::ReplayRow& row) {
    namespace library = oa::ui::library;
    if (replay_data::damaged(row.replay)) {
        row.indexing = false;
        return oa::ui::replay_shelf::RowRead::read;
    }
    const bool refused = row.replay.read_stamp.has_value();
    const bool waiting = !refused && (!row.replay.timeline.has_value() ||
                                      oademo::timeline_wants_events(*row.replay.timeline));
    row.indexing = recording_index_spawns() && waiting;
    if (row.replay.timeline.has_value() && !row.replay.timeline->empty()) {
        const std::optional<oademo::TimelineIndex> parsed =
            oademo::parse_timeline_index(*row.replay.timeline);
        if (parsed) {
            row.length_ticks = parsed->length_ticks;
            row.standings.resize(row.replay.players.size());
            for (std::size_t place = 0; place < row.replay.players.size(); ++place) {
                const replay_data::Player& player = row.replay.players[place];
                library::PlayerStanding& standing = row.standings[place];
                standing.result = result_for(player.number, parsed->result.winners);
                for (const oademo::IndexPlayer& one : parsed->players) {
                    if (one.number != player.number)
                        continue;
                    if (one.watcher) {
                        standing.result = library::RecordedResult::none;
                        standing.known = false;
                        break;
                    }
                    standing.known = true;
                    standing.kills = one.final.kills;
                    standing.losses = one.final.losses;
                    break;
                }
            }
            for (const oademo::IndexMarker& marker : parsed->markers) {
                if (marker.kind == oademo::MarkerKind::chat)
                    continue;
                library::TimelineMark mark;
                mark.tick = marker.tick;
                mark.player = marker.player;
                mark.commander = marker.kind == oademo::MarkerKind::commander_death;
                row.marks.push_back(mark);
            }
        }
    }
    if (!recording_index_spawns())
        return oa::ui::replay_shelf::RowRead::left_out;
    return waiting ? oa::ui::replay_shelf::RowRead::unread : oa::ui::replay_shelf::RowRead::read;
}

bool pump_recording_index(
    oa::ui::replay_shelf::Shelf& shelf,
    const oa::ui::library::Library& model,
    bool library_open,
    bool in_match,
    const Runtime& runtime
) {
#if !defined(OA_PROCESS_SPAWNING) || !OA_PROCESS_SPAWNING || defined(__ANDROID__)
    static_cast<void>(shelf);
    static_cast<void>(model);
    static_cast<void>(library_open);
    static_cast<void>(in_match);
    static_cast<void>(runtime);
    return false;
#else
    ShelfDrive drive;
    drive.shelf = &shelf;
    drive.model = &model;
    drive.runtime = &runtime;
    oa::app::replay_index::IndexPump pump;
    pump.run = library_open && !in_match && shelf.listed && !runtime.user_folder.empty();
    pump.user_folder = runtime.user_folder;
    pump.game_dir = runtime.folder;
    pump.preferences_file =
        runtime.preferences_file.value_or(oa::platform::preferences::default_file());
    pump.context = &drive;
    pump.next_path = shelf_next_path;
    pump.prepare = shelf_prepare;
    pump.store_text = shelf_store_text;
    pump.store_refusal = shelf_store_refusal;
    pump.log = shelf_log;
    pump.stopped = shelf_stopped;
    return oa::app::replay_index::pump_index(shelf_job, pump);
#endif
}

void stop_recording_index() {
#if defined(OA_PROCESS_SPAWNING) && OA_PROCESS_SPAWNING && !defined(__ANDROID__)
    static_cast<void>(oa::app::replay_index::stop_index_job(shelf_job));
    drop_pass_import();
#endif
}

} // namespace oa::kingdoms::app
