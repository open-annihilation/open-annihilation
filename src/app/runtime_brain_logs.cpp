// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The brain log and the training record, and the replay seats a playback seats
// to write it. The simulation hands over lines and samples; this file is the
// only place they are written. A turn's samples are kept until the turn
// returns, then written. The file is not flushed after each line.

#include "oa/app/runtime.hpp"

#include "benchmark_thread_cpu.hpp"
#include "brain_lab_state.hpp"
#include "oa/app/brain_lab.hpp"
#include "oa/app/brain_match.hpp"
#include "oa/app/brain_record_file.hpp"
#include "oa/app/brain_seats.hpp"
#include "oa/app/order_log_line.hpp"
#include "oa/app/package_install.hpp"
#include "oa/app/package_install/prompts.hpp"
#include "oa/core/game_state.h"
#include "oa/core/player.h"
#include "oa/core/player_setup.h"
#include "oa/core/unit.h"
#include "oa/core/world.h"
#include "oa/data/script_host/script_host.hpp"
#include "oa/formats/oabrain/manifest.hpp"
#include "oa/formats/zip/stream.hpp"
#include "oa/platform/files.hpp"
#include "oa/sim/brains/logs.hpp"
#include "oa/sim/brains/seat.hpp"
#include "oa/sim/match_runtime.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <exception>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace oa::app {
namespace {

static_assert(brain_record_seat_count == OA_PLAYER_COUNT);
// --replay-brain-millis stops at this. It is the phase limit, written as
// 10000 in the option parser so that library does not include this host.
static_assert(oa::data::script_host::default_time_limit.count() == 10000);

struct CopiedFeature {
    char name[32]{};
    uint8_t rank{};
    uint32_t dims[4]{};
    std::vector<int32_t> values;
};

struct CopiedSample {
    uint8_t player{};
    uint32_t tick{};
    uint8_t feature_count{};
    CopiedFeature features[oa::sim::brains::record_feature_cap]{};
    bool decision_tensor{};
    int64_t decision{};
    uint8_t decision_rank{};
    uint32_t decision_dims[4]{};
    std::vector<int32_t> decision_values;
};

void copy_name(char* out, const char* text) noexcept {
    std::size_t index = 0;
    if (text != nullptr) {
        while (index < 31 && text[index] != '\0') {
            out[index] = text[index];
            ++index;
        }
    }
    out[index] = '\0';
}

CopiedSample copy_sample(const oa::sim::brains::RecordSample& sample) {
    CopiedSample copied;
    copied.player = sample.player;
    copied.tick = sample.tick;
    const uint8_t count = sample.feature_count < oa::sim::brains::record_feature_cap
                              ? sample.feature_count
                              : oa::sim::brains::record_feature_cap;
    copied.feature_count = count;
    for (uint8_t index = 0; index < count; ++index) {
        const oa::sim::brains::FeatureView& feature = sample.features[index];
        CopiedFeature& held = copied.features[index];
        copy_name(held.name, feature.name);
        held.rank = feature.rank;
        for (uint8_t axis = 0; axis < 4; ++axis)
            held.dims[axis] = feature.dims[axis];
        if (feature.values.data() != nullptr)
            held.values.assign(feature.values.begin(), feature.values.end());
    }
    copied.decision_tensor = sample.decision.tensor;
    copied.decision = sample.decision.whole;
    copied.decision_rank = sample.decision.rank;
    for (uint8_t axis = 0; axis < 4; ++axis)
        copied.decision_dims[axis] = sample.decision.dims[axis];
    if (sample.decision.values.data() != nullptr)
        copied.decision_values.assign(sample.decision.values.begin(), sample.decision.values.end());
    return copied;
}

void write_all(std::ofstream& out, std::string_view text) {
    std::size_t done = 0;
    while (done < text.size()) {
        const std::size_t room = text.size() - done;
        const std::size_t step = room > (std::size_t{1} << 20) ? (std::size_t{1} << 20) : room;
        out.write(text.data() + done, static_cast<std::streamsize>(step));
        done += step;
    }
}

void append_json_string(std::string& out, std::string_view text) {
    static constexpr char hex[] = "0123456789abcdef";
    out.push_back('"');
    for (unsigned char byte : text) {
        if (byte == '\\' || byte == '"') {
            out.push_back('\\');
            out.push_back(static_cast<char>(byte));
        } else if (byte < 0x20) {
            out.append("\\u00");
            out.push_back(hex[byte >> 4]);
            out.push_back(hex[byte & 0x0f]);
        } else {
            out.push_back(static_cast<char>(byte));
        }
    }
    out.push_back('"');
}

void append_number(std::string& out, int64_t value) {
    out.append(std::to_string(value));
}

void append_u32(std::string& out, uint32_t value) {
    out.append(std::to_string(value));
}

void append_tensor(
    std::string& out, const uint32_t* dims, uint8_t rank, const int32_t* values, std::size_t count
) {
    out.append("{\"shape\":[");
    for (uint8_t axis = 0; axis < rank; ++axis) {
        if (axis != 0)
            out.push_back(',');
        append_u32(out, dims[axis]);
    }
    out.append("],\"values\":[");
    if (values != nullptr) {
        for (std::size_t index = 0; index < count; ++index) {
            if (index != 0)
                out.push_back(',');
            append_number(out, values[index]);
        }
    }
    out.append("]}");
}

struct HeaderSeat {
    int seat{};
    bool builtin{true};
    std::string brain;
    std::string version;
    std::string level{"hard"};
    /// A replay seat beside a recorded player, which names that player's side.
    bool replay{};
    std::string side;
};

/// The record's header line.
///
/// A playback's header states the recording's own visibility rules after
/// the seed, by the names the game's settings use: mapping, line of sight
/// and altitude sight.
///
/// @param map the map's name
/// @param seed the match's seed
/// @param seats the seats, in index order
/// @param visibility a playback's rules (Game.visibility_flags bits), or empty
/// @return the line, with its newline
std::string header_line(
    std::string_view map,
    uint32_t seed,
    const std::vector<HeaderSeat>& seats,
    std::optional<uint8_t> visibility
) {
    std::string line = "{\"kind\":\"header\",\"format\":1,\"map\":";
    append_json_string(line, map);
    line.append(",\"seed\":");
    append_u32(line, seed);
    if (visibility) {
        const auto rule = [&](const char* name, unsigned bit, bool last) {
            line.append("\"");
            line.append(name);
            line.append((*visibility & bit) != 0 ? "\":true" : "\":false");
            if (!last)
                line.push_back(',');
        };
        line.append(",\"visibility\":{");
        rule("mapping", OA_VISIBILITY_MAPPING, false);
        rule("line_of_sight", OA_VISIBILITY_LINE_OF_SIGHT, false);
        rule("altitude_sight", OA_VISIBILITY_ALTITUDE_SIGHT, true);
        line.push_back('}');
    }
    line.append(",\"seats\":[");
    for (std::size_t index = 0; index < seats.size(); ++index) {
        if (index != 0)
            line.push_back(',');
        const HeaderSeat& seat = seats[index];
        line.append("{\"seat\":");
        append_number(line, seat.seat);
        line.append(",\"brain\":");
        append_json_string(
            line, seat.builtin ? std::string_view("builtin") : std::string_view(seat.brain)
        );
        if (!seat.builtin && !seat.version.empty()) {
            line.append(",\"version\":");
            append_json_string(line, seat.version);
        }
        line.append(",\"level\":");
        append_json_string(line, seat.level);
        if (seat.replay) {
            line.append(",\"replay\":true,\"side\":");
            append_json_string(line, seat.side);
        }
        line.push_back('}');
    }
    line.append("]}\n");
    return line;
}

void append_features_copied(std::string& line, const CopiedSample& sample) {
    line.append(",\"features\":{");
    for (uint8_t index = 0; index < sample.feature_count; ++index) {
        if (index != 0)
            line.push_back(',');
        const CopiedFeature& feature = sample.features[index];
        append_json_string(line, feature.name);
        line.push_back(':');
        append_tensor(
            line, feature.dims, feature.rank, feature.values.data(), feature.values.size()
        );
    }
    line.push_back('}');
}

void append_decision_copied(std::string& line, const CopiedSample& sample) {
    line.append(",\"decision\":");
    if (!sample.decision_tensor) {
        append_number(line, sample.decision);
        return;
    }
    append_tensor(
        line,
        sample.decision_dims,
        sample.decision_rank,
        sample.decision_values.data(),
        sample.decision_values.size()
    );
}

std::string sample_line(const CopiedSample& sample) {
    std::string line = "{\"kind\":\"sample\",\"tick\":";
    append_u32(line, sample.tick);
    line.append(",\"seat\":");
    append_number(line, static_cast<int64_t>(sample.player) + 1);
    append_features_copied(line, sample);
    append_decision_copied(line, sample);
    line.append("}\n");
    return line;
}

std::string sample_line(const oa::sim::brains::RecordSample& sample) {
    return sample_line(copy_sample(sample));
}

/// One replay seat's result: the recorded player's live units and outcome.
///
/// Keys stay in the order a match's result line keeps them: `kind`, `seat`,
/// `winner`, `tick`, `units`, `outcome`, `reason`, then `decided` when the
/// game was decided and `removed` when the seat was. A recording holds no
/// fixed alliance number, so there is no `team`. `reason` is `replay`, or
/// `removed` for a seat removed before the end.
///
/// @param seat the recorded slot, from 1
/// @param outcome `won`, `lost` or `unknown`
/// @param tick the tick the playback ended at
/// @param units the player's live units then
/// @param decided the tick that decided the game, or empty
/// @param removed the tick the seat was removed at, or empty
/// @return the line, with its newline
std::string replay_result_line(
    int seat,
    std::string_view outcome,
    uint32_t tick,
    uint32_t units,
    std::optional<uint32_t> decided,
    std::optional<uint32_t> removed
) {
    std::string line = "{\"kind\":\"result\",\"seat\":";
    append_number(line, seat);
    line.append(outcome == "won" ? ",\"winner\":true" : ",\"winner\":false");
    line.append(",\"tick\":");
    append_u32(line, tick);
    line.append(",\"units\":");
    append_u32(line, units);
    line.append(",\"outcome\":");
    append_json_string(line, outcome);
    line.append(removed ? ",\"reason\":\"removed\"" : ",\"reason\":\"replay\"");
    if (decided) {
        line.append(",\"decided\":");
        append_u32(line, *decided);
    }
    if (removed) {
        line.append(",\"removed\":");
        append_u32(line, *removed);
    }
    line.append("}\n");
    return line;
}

/// Counts each player's live units, as the `demo player:` lines count them:
/// every unit slot that holds a unit type.
///
/// @param world the world
/// @return the count for each player
std::array<uint32_t, OA_PLAYER_COUNT> live_units_by_owner(const oa::World& world) {
    std::array<uint32_t, OA_PLAYER_COUNT> live{};
    for (uint32_t slot = 1; slot < world.unit_slot_count; ++slot) {
        const oa::Unit& unit = world.units[slot];
        if (unit.type_index == 0 || unit.owner_index >= OA_PLAYER_COUNT)
            continue;
        ++live[unit.owner_index];
    }
    return live;
}

/// Tells whether a player played the recorded game: in use, mirrored and not
/// watching.
///
/// @param world the world
/// @param player the player
/// @return true for a recorded player
bool recorded_player(const oa::World& world, uint8_t player) {
    const oa::Player& record = world.game.players[player];
    if (record.in_use == 0 || record.status != OA_PLAYER_STATUS_MIRRORED)
        return false;
    const oa::PlayerSetupInfo* info = oa::world_player_info(&world, &record);
    return info == nullptr || (info->options & OA_SETUP_OPTION_WATCHER) == 0;
}

namespace install = oa::app::package_install;
namespace zip = oa::formats::zip;

/// Reads bytes at an offset of an open package, for the zip reader.
///
/// @param context the package's input stream
/// @param offset where to start, in bytes from the start of the package
/// @param bytes where the bytes go
/// @return true when every byte was read
bool read_packed_at(void* context, uint64_t offset, std::span<uint8_t> bytes) {
    auto* input = static_cast<std::ifstream*>(context);
    if (input == nullptr ||
        offset > static_cast<uint64_t>(std::numeric_limits<std::streamoff>::max()))
        return false;
    input->clear();
    input->seekg(static_cast<std::streamoff>(offset));
    if (!*input)
        return false;
    input->read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    return input->gcount() == static_cast<std::streamsize>(bytes.size());
}

/// Reads a packed brain, a `.oabrain` file, as the installer opens one,
/// without installing it.
///
/// The installer's checks run first. Every file a brain may hold is then
/// read whole, in byte order of its path.
///
/// @param file the package
/// @param[out] error a sentence when nothing is returned
/// @return the brain, or nothing when it cannot be read
std::optional<InstalledBrain> read_packed_brain(const fs::path& file, std::string& error) {
    const install::PackageKind* kind = install::kind_for_file(file);
    const install::PackageResult opened = install::open_package(file);
    if (!opened.package) {
        error = kind != nullptr ? install::refusal_text(*kind, opened.problem)
                                : std::string("the package could not be opened");
        for (const std::string& detail : opened.problem.lines)
            error += "; " + detail;
        return std::nullopt;
    }
    const install::Package& package = *opened.package;
    std::ifstream input(file, std::ios::binary);
    if (!input) {
        error = "the package could not be opened";
        return std::nullopt;
    }
    zip::SourceHooks source;
    source.context = &input;
    source.read_at = &read_packed_at;
    InstalledBrain brain;
    brain.folder = file;
    for (const install::PackagedFile& packed : package.files) {
        if (packed.entry >= package.directory.entries.size() || packed.name.empty() ||
            packed.name.back() == '/')
            continue;
        const zip::StreamEntry& entry = package.directory.entries[packed.entry];
        if (entry.directory)
            continue;
        std::vector<uint8_t> bytes;
        zip::ZipError failure{};
        if (!zip::read_stream_entry(
                source, package.archive_bytes, entry, installed_package_bytes, bytes, failure
            )) {
            error = packed.name + " cannot be read";
            return std::nullopt;
        }
        brain.files.emplace_back(packed.name, std::move(bytes));
    }
    std::sort(brain.files.begin(), brain.files.end(), [](const auto& left, const auto& right) {
        return left.first < right.first;
    });
    const auto manifest =
        std::find_if(brain.files.begin(), brain.files.end(), [](const auto& held) {
            return held.first == oa::formats::oabrain::manifest_file;
        });
    if (manifest == brain.files.end()) {
        error = "oabrain.yaml is missing";
        return std::nullopt;
    }
    std::vector<oa::formats::oabrain::Problem> problems;
    if (!oa::formats::oabrain::read_manifest(manifest->second, brain.manifest, problems)) {
        error = problems.empty() ? "oabrain.yaml could not be read"
                                 : oa::formats::oabrain::describe(problems.front());
        return std::nullopt;
    }
    for (const auto& held : brain.files) {
        if (oa::formats::oabrain::file_role(held.first, brain.manifest) ==
            oa::formats::oabrain::FileRole::outside) {
            error = held.first + " is not a file a brain may hold";
            return std::nullopt;
        }
    }
    return brain;
}

/// Tells whether a name is a packed brain's: it ends in `.oabrain`, in any case.
///
/// @param name the brain as the command named it
/// @return true for a package
bool packed_brain_name(std::string_view name) {
    constexpr std::string_view extension = ".oabrain";
    if (name.size() <= extension.size())
        return false;
    const std::string_view tail = name.substr(name.size() - extension.size());
    for (std::size_t index = 0; index < extension.size(); ++index) {
        char letter = tail[index];
        if (letter >= 'A' && letter <= 'Z')
            letter = static_cast<char>(letter - 'A' + 'a');
        if (letter != extension[index])
            return false;
    }
    return true;
}

/// Reads the brain a playback's replay seats play: a package, a folder or an
/// installed brain's id.
///
/// @param brain the brain as the command named it
/// @param user_brains the user folder's brains folder
/// @param[out] error a sentence when nothing is returned
/// @return the brain, or nothing when it cannot be read
std::optional<InstalledBrain>
read_replay_brain(std::string_view brain, const fs::path& user_brains, std::string& error) {
    if (packed_brain_name(brain))
        return read_packed_brain(oa::platform::path_from_utf8(brain), error);
    if (brain_match_folder(brain)) {
        const fs::path folder = oa::platform::path_from_utf8(brain);
        return read_installed_brain(
            folder.parent_path(), oa::platform::path_to_utf8(folder.filename()), error
        );
    }
    return read_installed_brain(user_brains, brain, error);
}

/// Prints a line a replay seat printed, on standard error.
void replay_printed(void*, uint8_t player, uint32_t tick, std::string_view line) {
    std::cerr << "replay brain: slot " << static_cast<int>(player) + 1 << " tick " << tick << ": "
              << line << '\n';
}

/// Why a replay seat was not seated, as one sentence.
///
/// @param outcome what seating came to
/// @return the reason
std::string replay_refusal(const oa::sim::brains::SeatOutcome& outcome) {
    if (outcome.reason[0] != '\0')
        return std::string(outcome.reason.data());
    std::string described = oa::data::script_host::describe(outcome.error);
    if (!described.empty())
        return described;
    return "the brain could not be seated";
}

std::string
order_header_line(std::string_view map, uint32_t seed, const std::vector<HeaderSeat>& seats) {
    std::string line = "{\"kind\":\"header\",\"format\":1,\"map\":";
    append_json_string(line, map);
    line.append(",\"seed\":");
    append_u32(line, seed);
    line.append(",\"seats\":[");
    for (std::size_t seat_at = 0; seat_at < seats.size(); ++seat_at) {
        if (seat_at != 0)
            line.push_back(',');
        const HeaderSeat& seat = seats[seat_at];
        line.append("{\"seat\":");
        append_number(line, seat.seat);
        line.append(",\"controller\":");
        append_json_string(
            line, seat.builtin ? std::string_view("builtin") : std::string_view("brain")
        );
        line.append(",\"brain\":");
        if (seat.builtin || seat.brain.empty())
            line.append("null");
        else
            append_json_string(line, seat.brain);
        line.push_back('}');
    }
    line.append("]}\n");
    return line;
}

} // namespace

struct Runtime::BrainTraceFiles {
    std::ofstream log;
    std::ofstream record;
    BrainRecordWriter records;
    bool log_ready{};
    bool record_ready{};
    bool record_noted{};
    std::string pending_lines;
    std::vector<CopiedSample> pending_samples;
    std::vector<std::string> pending_turns;
    bool turns_clock_lost{};
    std::array<bool, OA_PLAYER_COUNT> turn_open{};
    std::array<uint64_t, OA_PLAYER_COUNT> turn_cpu{};
    std::array<uint64_t, OA_PLAYER_COUNT> turn_instructions{};

    BrainTraceFiles() : records(record) {}

    ~BrainTraceFiles() noexcept {
        try {
            records.release_all();
            records.flush();
        } catch (...) {
        }
    }

    void begin() {
        try {
            records.release_all();
            records.flush();
        } catch (...) {
        }
        log.close();
        record.close();
        log.clear();
        record.clear();
        records.reset();
        log_ready = false;
        record_ready = false;
        record_noted = false;
        pending_lines.clear();
        pending_samples.clear();
        pending_turns.clear();
        turns_clock_lost = false;
        turn_open.fill(false);
        turn_cpu.fill(0);
        turn_instructions.fill(0);
    }

    void note_full_message() {
        if (record_noted)
            return;
        record_noted = true;
        std::cerr << "brain record is full\n";
    }

    void write_record(std::string line) {
        if (!record_ready)
            return;
        if (records.write_line(std::move(line)))
            note_full_message();
    }

    void take_lines(std::string_view text) {
        if (!log_ready) {
            pending_lines.append(text.data(), text.size());
            return;
        }
        write_all(log, text);
        log.flush();
    }
};

void Runtime::destroy_brain_trace_files(BrainTraceFiles* state) noexcept {
    delete state;
}

struct Runtime::OrderLogState {
    std::ofstream file;
    bool ready{false};
    std::vector<std::string> pending;

    void begin() {
        file.close();
        file.clear();
        ready = false;
        pending.clear();
    }

    void write_line(std::string_view text) {
        std::size_t done = 0;
        while (done < text.size()) {
            const std::size_t room = text.size() - done;
            const std::size_t step = room > (std::size_t{1} << 20) ? (std::size_t{1} << 20) : room;
            file.write(text.data() + done, static_cast<std::streamsize>(step));
            done += step;
        }
        file.flush();
    }
};

void Runtime::destroy_order_log(OrderLogState* state) noexcept {
    delete state;
}

void Runtime::order_log_notice(
    void* context, const oa::sim::match_runtime::IssuedOrder& order
) noexcept {
    auto* runtime = static_cast<Runtime*>(context);
    if (runtime == nullptr || runtime->order_log_ == nullptr)
        return;
    try {
        const std::string line = order_log_line(order);
        OrderLogState& files = *runtime->order_log_;
        if (files.ready)
            files.write_line(line);
        else
            files.pending.push_back(line);
    } catch (const std::exception&) {
    }
}

void Runtime::brain_log_lines(void* context, std::string_view text) noexcept {
    auto* runtime = static_cast<Runtime*>(context);
    if (runtime == nullptr)
        return;
    // A windowed Brain Lab match shows the lines in its console.
    runtime->brain_lab_take_log(text);
    if (runtime->brain_trace_files_ == nullptr)
        return;
    try {
        runtime->brain_trace_files_->take_lines(text);
    } catch (const std::exception&) {
    }
}

void Runtime::brain_log_sample(
    void* context, const oa::sim::brains::RecordSample& sample
) noexcept {
    auto* runtime = static_cast<Runtime*>(context);
    if (runtime == nullptr || runtime->brain_trace_files_ == nullptr)
        return;
    try {
        BrainTraceFiles& files = *runtime->brain_trace_files_;
        if (!files.record_ready)
            files.pending_samples.push_back(copy_sample(sample));
        else if (files.records.take_line(sample_line(sample)))
            files.note_full_message();
    } catch (const std::exception&) {
    }
}

void Runtime::brain_turn_bound(void* context, uint8_t player, bool after) noexcept {
    auto* runtime = static_cast<Runtime*>(context);
    if (runtime == nullptr || runtime->match_ == nullptr || player >= OA_PLAYER_COUNT)
        return;
    if (runtime->brain_trace_files_ == nullptr)
        return;
    try {
        BrainTraceFiles& files = *runtime->brain_trace_files_;
        const auto lose_clock = [&files]() {
            files.turns_clock_lost = true;
            files.turn_open.fill(false);
            std::cerr << "--brain-turn-times: the thread processor clock stopped answering\n";
        };
        if (!after) {
            files.records.begin_turn(player);
            if (!runtime->options_.brain_turn_times || files.turns_clock_lost)
                return;
            const oa::Player& record = runtime->match_->state().game.players[player];
            const bool computer = record.in_use != 0 && record.status == OA_PLAYER_STATUS_COMPUTER;
            const bool replay = oa::sim::brains::replay_brain_seated(*runtime->match_, player);
            if (!computer && !replay)
                return;
            const std::optional<uint64_t> cpu = benchmark_timing::thread_cpu_nanoseconds();
            if (!cpu.has_value()) {
                lose_clock();
                return;
            }
            files.turn_open[player] = true;
            files.turn_cpu[player] = *cpu;
            files.turn_instructions[player] =
                oa::sim::brains::seat_instructions(*runtime->match_, player);
            return;
        }
        std::string turn_line;
        bool have_turn = false;
        if (files.turn_open[player] && !files.turns_clock_lost) {
            files.turn_open[player] = false;
            const std::optional<uint64_t> cpu_after = benchmark_timing::thread_cpu_nanoseconds();
            if (!cpu_after.has_value() || *cpu_after < files.turn_cpu[player]) {
                lose_clock();
            } else {
                const uint64_t micros = (*cpu_after - files.turn_cpu[player]) / 1000;
                const uint64_t used = oa::sim::brains::seat_instructions(*runtime->match_, player);
                const uint64_t before = files.turn_instructions[player];
                const uint64_t charge = used >= before ? used - before : 0;
                turn_line = brain_record_turn_line(
                    runtime->match_->state().game.tick, static_cast<int>(player) + 1, micros, charge
                );
                have_turn = true;
            }
        }
        files.records.end_turn(player);
        if (!have_turn)
            return;
        if (files.record_ready)
            files.write_record(std::move(turn_line));
        else
            files.pending_turns.push_back(std::move(turn_line));
    } catch (const std::exception&) {
    }
}

void Runtime::install_brain_log_hooks() {
    if (options_.brain_turn_times && !benchmark_timing::thread_cpu_nanoseconds().has_value())
        throw std::runtime_error(
            "--brain-turn-times needs a thread processor clock, which this build does not have"
        );
    if (match_ == nullptr)
        return;
    // A windowed Brain Lab match reads the log as its console and keeps no
    // file unless a flag names one. The file holder is created only then,
    // so a Lab window does not keep every line in memory.
    const bool lab = brain_lab_collecting();
    const BrainLogHold held = brain_log_hold(
        lab,
        !options_.brain_trace.empty(),
        !options_.brain_record.empty(),
        !options_.order_log.empty()
    );
    if (!lab && !held.files)
        return;
    if (held.files) {
        if (brain_trace_files_ == nullptr)
            brain_trace_files_.reset(new BrainTraceFiles());
        brain_trace_files_->begin();
    }
    if (held.log_hooks) {
        oa::sim::brains::LogHooks hooks;
        hooks.context = this;
        if (held.lines)
            hooks.lines = &Runtime::brain_log_lines;
        if (held.samples)
            hooks.sample = &Runtime::brain_log_sample;
        oa::sim::brains::set_log_hooks(*match_, hooks);
    }
    if (held.orders) {
        if (order_log_ == nullptr)
            order_log_.reset(new OrderLogState());
        order_log_->begin();
        match_->order_hooks.context = this;
        match_->order_hooks.order_given = &Runtime::order_log_notice;
    }
    match_->seat_turn_watch = {};
    // The watch releases a turn's record lines after the turn returns, and
    // reads the turn's time when that flag is set. A record with the flag
    // off still needs the watch, or the lines would stay unwritten.
    if (held.samples) {
        match_->seat_turn_watch.context = this;
        match_->seat_turn_watch.bound = &Runtime::brain_turn_bound;
    }
}

void Runtime::open_brain_log_files() {
    if (match_ == nullptr)
        return;
    if (brain_trace_files_ == nullptr && options_.order_log.empty())
        return;
    BrainTraceFiles* files = brain_trace_files_.get();
    if (files != nullptr && !options_.brain_trace.empty()) {
        files->log.open(
            oa::platform::path_from_utf8(options_.brain_trace), std::ios::binary | std::ios::trunc
        );
        if (!files->log)
            throw std::runtime_error("cannot create the brain log " + options_.brain_trace);
        files->log_ready = true;
        if (!files->pending_lines.empty()) {
            write_all(files->log, files->pending_lines);
            files->log.flush();
            files->pending_lines.clear();
        }
    }
    const bool want_record = files != nullptr && !options_.brain_record.empty();
    const bool want_orders = order_log_ != nullptr && !options_.order_log.empty();
    if (!want_record && !want_orders)
        return;
    if (want_record) {
        files->record.open(
            oa::platform::path_from_utf8(options_.brain_record), std::ios::binary | std::ios::trunc
        );
        if (!files->record)
            throw std::runtime_error("cannot create the brain record " + options_.brain_record);
        files->record_ready = true;
    }

    const auto level_word = [this]() {
        const int32_t difficulty = match_->state().game.difficulty;
        if (difficulty == OA_DIFFICULTY_EASY)
            return std::string("easy");
        if (difficulty == OA_DIFFICULTY_MEDIUM)
            return std::string("medium");
        return std::string("hard");
    };

    struct Named {
        bool builtin{true};
        std::string id;
        std::string version;
        std::string level;
    };

    const auto describe_choice = [this, &level_word](const BrainSeatChoice& choice) {
        Named named;
        named.level = level_word();
        fs::path brains_folder = user_folder() / std::string(brains_folder_name);
        std::string id = choice.id;
        if (!choice.folder.empty()) {
            brains_folder = choice.folder.parent_path();
            const std::string file_name = oa::platform::path_to_utf8(choice.folder.filename());
            if (!file_name.empty())
                id = file_name;
        }
        std::string error;
        const std::optional<InstalledBrain> installed =
            read_installed_brain(brains_folder, id, error);
        if (!installed)
            return named;
        ResolvedSeat resolved;
        if (!resolve_seat(*installed, choice, resolved, error))
            return named;
        named.builtin = false;
        named.id = installed->manifest.id;
        named.version = resolved.version;
        named.level = resolved.level.empty() ? named.level : resolved.level;
        return named;
    };

    std::optional<std::array<BrainMatchSeat, 2>> parsed;
    if (!options_.brain_match.empty()) {
        std::string error;
        parsed = parse_brain_match(options_.brain_match, options_.brain_levels, error);
    }
    std::vector<HeaderSeat> seats;
    for (uint8_t player = 0; player < OA_PLAYER_COUNT; ++player) {
        const oa::Player& record = match_->state().game.players[player];
        if (record.in_use == 0 || record.status != OA_PLAYER_STATUS_COMPUTER)
            continue;
        HeaderSeat seat;
        seat.seat = static_cast<int>(player) + 1;
        seat.level = level_word();
        if (brain_lab_ != nullptr && brain_lab_->has_setup &&
            static_cast<std::size_t>(player) < brain_lab_->setup.seats.size() &&
            brain_lab_seat_builtin(brain_lab_->setup.seats[player].brain)) {
            seat.level = brain_record_builtin_level(brain_lab_->setup.seats[player].level);
            seats.push_back(std::move(seat));
            continue;
        }
        if (parsed && player < 2 && brain_match_builtin((*parsed)[player].spec)) {
            const std::string& asked = (*parsed)[player].level;
            seat.level = asked.empty() ? std::string("hard") : asked;
            seats.push_back(std::move(seat));
            continue;
        }
        if (brain_seat_choices_[player].has_value()) {
            const Named named = describe_choice(*brain_seat_choices_[player]);
            if (!named.builtin) {
                seat.builtin = false;
                seat.brain = named.id;
                seat.version = named.version;
                seat.level = named.level;
            }
            seats.push_back(std::move(seat));
            continue;
        }
        for (const BrainSeat& seated : seated_brains_) {
            if (seated.player != player || seated.id.empty())
                continue;
            seat.builtin = false;
            seat.brain = seated.id;
            seat.version = seated.version;
            if (!seated.level.empty())
                seat.level = seated.level;
            break;
        }
        seats.push_back(std::move(seat));
    }
    // A playback's replay seats, each beside its recorded player. The player's
    // name is not written.
    for (const ReplayBrainSeat& watched : replay_brains_) {
        if (!oa::sim::brains::replay_brain_seated(*match_, watched.player))
            continue;
        HeaderSeat seat;
        seat.seat = static_cast<int>(watched.player) + 1;
        seat.builtin = false;
        seat.brain = watched.id;
        seat.version = watched.version;
        seat.level = watched.level;
        seat.replay = true;
        const oa::World& world = match_->state();
        const oa::PlayerSetupInfo* info =
            oa::world_player_info(&world, &world.game.players[watched.player]);
        const oa::Side* side = info != nullptr ? oa::world_side(&world, info->side) : nullptr;
        if (side != nullptr) {
            std::size_t length = 0;
            while (length < sizeof side->name && side->name[length] != '\0')
                ++length;
            seat.side.assign(side->name, length);
        }
        seats.push_back(std::move(seat));
    }
    const std::string& map_name =
        options_.brain_map.empty() ? selected_map_name_runtime_ : options_.brain_map;
    if (want_record) {
        files->write_record(header_line(map_name, brain_match_seed_, seats, replay_visibility_));
        for (const CopiedSample& sample : files->pending_samples)
            files->write_record(sample_line(sample));
        files->pending_samples.clear();
        for (const std::string& line : files->pending_turns)
            files->write_record(line);
        files->pending_turns.clear();
    }
    if (want_orders) {
        OrderLogState& orders = *order_log_;
        orders.file.open(
            oa::platform::path_from_utf8(options_.order_log), std::ios::binary | std::ios::trunc
        );
        if (!orders.file)
            throw std::runtime_error("cannot create the order log " + options_.order_log);
        orders.write_line(order_header_line(map_name, brain_match_seed_, seats));
        for (const std::string& line : orders.pending)
            orders.write_line(line);
        orders.pending.clear();
        orders.ready = true;
    }
}

void Runtime::write_brain_record_results(std::span<const BrainRecordSeat> seats, uint32_t tick) {
    if (brain_trace_files_ == nullptr || !brain_trace_files_->record_ready)
        return;
    brain_trace_files_->records.release_all();
    for (const BrainRecordSeat& seat : seats)
        brain_trace_files_->write_record(brain_record_result_line(seat, tick));
    brain_trace_files_->records.flush();
}

void Runtime::replay_brain_stopped(
    void* context, uint8_t player, uint32_t tick, const oa::data::script_host::ScriptError& error
) {
    std::string reason = oa::data::script_host::describe(error);
    if (reason.empty())
        reason = error.message;
    std::cout << "replay brain: slot " << static_cast<int>(player) + 1 << " removed: " << reason
              << std::endl;
    auto* runtime = static_cast<Runtime*>(context);
    if (runtime == nullptr)
        return;
    for (ReplayBrainSeat& seated : runtime->replay_brains_) {
        if (seated.player != player || seated.removed)
            continue;
        seated.removed = true;
        seated.removed_tick = tick;
    }
}

void Runtime::seat_replay_brains(
    std::string_view brain,
    std::string_view level,
    const std::vector<std::pair<std::string, std::string>>& options,
    std::span<const uint8_t> players,
    uint8_t visibility,
    uint32_t turn_millis
) {
    replay_brains_.clear();
    replay_outcome_ = ReplayOutcome{};
    if (match_ == nullptr)
        return;
    // Each replay seat sees its player's sight as the recorded game kept it,
    // not the whole map the viewer is shown.
    match_->set_watch_rules(visibility);
    if (!brain.empty() && !players.empty()) {
        std::string error;
        const std::optional<InstalledBrain> installed =
            read_replay_brain(brain, user_folder() / std::string(brains_folder_name), error);
        if (!installed)
            throw std::runtime_error(
                "--replay-brain " + std::string(brain) + ": " +
                (error.empty() ? std::string("the brain could not be read") : error)
            );
        BrainSeatChoice choice;
        choice.id = installed->manifest.id;
        choice.level = std::string(level);
        choice.options = options;
        ResolvedSeat resolved;
        if (!resolve_seat(*installed, choice, resolved, error))
            throw std::runtime_error(
                "--replay-brain " + std::string(brain) + ": " +
                (error.empty() ? std::string("the brain could not be seated") : error)
            );
        store_brain_game_facts();
        oa::sim::brains::ReportHooks hooks;
        hooks.context = this;
        hooks.printed = &replay_printed;
        hooks.stopped = &Runtime::replay_brain_stopped;
        oa::sim::brains::set_report_hooks(*match_, hooks);
        for (const uint8_t player : players) {
            std::vector<oa::sim::brains::PackageFile> files;
            std::vector<oa::sim::brains::OptionValue> values;
            std::vector<oa::sim::brains::NetworkFile> networks;
            oa::sim::brains::SeatSpec spec =
                seat_spec(player, *installed, resolved, files, values, networks);
            // A decode may give a replay seat longer than a match seat's 250
            // milliseconds. The match seat's bank is unchanged.
            if (turn_millis != 0)
                spec.bank.call_time_limit = std::chrono::milliseconds(turn_millis);
            const oa::sim::brains::SeatOutcome outcome =
                oa::sim::brains::seat_replay_brain(*match_, spec);
            const int slot = static_cast<int>(player) + 1;
            if (outcome.result != oa::sim::brains::SeatResult::seated) {
                std::cout << "replay brain: slot " << slot
                          << " removed: " << replay_refusal(outcome) << std::endl;
                continue;
            }
            std::cout << "replay brain: slot " << slot << " watches " << installed->manifest.id
                      << ' ' << resolved.version << " at " << resolved.level << std::endl;
            ReplayBrainSeat seated;
            seated.player = player;
            seated.id = installed->manifest.id;
            seated.version = resolved.version;
            seated.level = resolved.level;
            replay_brains_.push_back(std::move(seated));
        }
    }
    replay_visibility_ = visibility;
    try {
        open_brain_log_files();
    } catch (...) {
        replay_visibility_.reset();
        throw;
    }
    replay_visibility_.reset();
}

void Runtime::follow_replay_outcome() {
    if (match_ == nullptr || replay_brains_.empty() || replay_outcome_.decided)
        return;
    const oa::World& world = match_->state();
    const std::array<uint32_t, OA_PLAYER_COUNT> live = live_units_by_owner(world);
    // Nothing is decided before every recorded player has had a unit.
    bool all_started = true;
    int32_t survivor = -1;
    for (uint8_t player = 0; player < OA_PLAYER_COUNT; ++player) {
        if (!recorded_player(world, player))
            continue;
        if (live[player] != 0)
            replay_outcome_.had_units[player] = true;
        if (!replay_outcome_.had_units[player])
            all_started = false;
        if (live[player] != 0 && survivor < 0)
            survivor = player;
    }
    if (!all_started || survivor < 0)
        return;
    const auto left = static_cast<uint8_t>(survivor);
    const auto same_alliance = [&](uint8_t player) {
        return player == left || (match_->allied(left, player) && match_->allied(player, left));
    };
    for (uint8_t player = 0; player < OA_PLAYER_COUNT; ++player)
        if (recorded_player(world, player) && live[player] != 0 && !same_alliance(player))
            return;
    replay_outcome_.decided = true;
    replay_outcome_.decided_tick = world.game.tick;
    for (uint8_t player = 0; player < OA_PLAYER_COUNT; ++player)
        replay_outcome_.won[player] = recorded_player(world, player) && same_alliance(player);
}

void Runtime::write_replay_brain_results() {
    if (brain_trace_files_ == nullptr || !brain_trace_files_->record_ready)
        return;
    BrainTraceFiles& files = *brain_trace_files_;
    files.records.release_all();
    if (match_ == nullptr || replay_brains_.empty()) {
        files.records.flush();
        return;
    }
    const oa::World& world = match_->state();
    const std::array<uint32_t, OA_PLAYER_COUNT> live = live_units_by_owner(world);
    const uint32_t tick = world.game.tick;
    for (const ReplayBrainSeat& watched : replay_brains_) {
        const uint8_t player = watched.player;
        // Decided when one alliance was left; otherwise the last tick says
        // only that a player with no unit lost.
        std::string_view outcome = live[player] == 0 ? "lost" : "unknown";
        std::optional<uint32_t> decided;
        if (replay_outcome_.decided) {
            outcome = replay_outcome_.won[player] ? "won" : "lost";
            decided = replay_outcome_.decided_tick;
        }
        std::optional<uint32_t> removed;
        if (watched.removed)
            removed = watched.removed_tick;
        brain_trace_files_->write_record(replay_result_line(
            static_cast<int>(player) + 1, outcome, tick, live[player], decided, removed
        ));
    }
    files.records.flush();
}

} // namespace oa::app
