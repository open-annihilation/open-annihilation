// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Joins the logs Core Prime's relay kept of one game into one recording.

#include "oa/kingdoms/session/recorder.hpp"
#include "oa/kingdoms/session/recording.hpp"
#include "oa/kingdoms/session/recording/game_file.hpp"
#include "oa/kingdoms/session/recording/recording_walk.hpp"

#include "oa/base/text.hpp"
#include "oa/kingdoms/netgame/records.hpp"
#include "oa/platform/files.hpp"

#include <algorithm>
#include <fstream>
#include <iterator>
#include <map>
#include <memory>
#include <system_error>
#include <utility>

namespace oa::kingdoms::session::recorder {
namespace {

namespace game_file = recording::game_file;

/// The most a game's logs may hold together, counted as the recording's chunks. All are
/// held to put them in order. At a busy minute's kilobyte a second, eight players' logs
/// of a three-hour battle hold about 90 MB.
constexpr std::size_t kLogsLimit = 4 * recording::kRecordingExpandLimit;
/// The bytes of the recording made before they go to the file.
constexpr std::size_t kWritePiece = std::size_t{1} << 20;

/// One payload of a log, with the time it passed and the player it came from.
struct Payload {
    uint64_t us{}; ///< microseconds since 1970
    uint32_t sender{};
    uint8_t direction{};
    std::span<const uint8_t> bytes{};
};

/// One relay log, opened.
struct Log {
    std::vector<uint8_t> bytes;
    recording::Cgr1Header header;
    std::vector<Payload> payloads;
    std::size_t chunk_bytes{}; ///< what the recording's chunks of all its payloads take
};

/// Finds the player a payload came from. A session message names none.
uint32_t payload_sender(std::span<const uint8_t> payload) {
    recording::Frames frames;
    uint32_t sender = 0;

    struct Seen {
        recording::Frames* frames;
        uint32_t* sender;
    } seen{&frames, &sender};

    frames.hook = &seen;
    frames.deliver = [](void* hook, std::span<const uint8_t>) {
        const auto& found = *static_cast<Seen*>(hook);
        *found.sender = found.frames->sender;
        return true;
    };
    const auto layout = oa::kingdoms::netgame::records::kingdoms_record_layout();
    recording::CaptureCounts counts;
    (void)recording::split_capture_payload(
        payload,
        &layout,
        counts,
        recording::CaptureFraming::relay,
        [](std::span<const uint8_t>) { return true; },
        frames
    );
    return sender;
}

/// Tells whether a file's name has an ending, in capitals or not.
bool ends_in(const std::filesystem::path& file, std::string_view ending) {
    return oa::base::text::iequals(oa::platform::path_to_utf8(file.extension()), ending);
}

/// Opens a relay log. Any other file gives null.
/// @param[out] past_limit the log's size when it is refused for that
std::unique_ptr<Log> read_log(const std::filesystem::path& path, recording::PastLimit& past_limit) {
    std::error_code error;
    const auto size = std::filesystem::file_size(path, error);
    past_limit = {};
    if (error)
        return nullptr;
    if (size > recording::kRecordingExpandLimit) {
        past_limit = {.size = size, .limit = recording::kRecordingExpandLimit};
        return nullptr;
    }
    std::ifstream in(path, std::ios::binary);
    auto log = std::make_unique<Log>();
    log->bytes.assign(std::istreambuf_iterator<char>(in), {});
    if (recording::zstd_frame(log->bytes)) {
        std::vector<uint8_t> opened;
        if (!recording::inflate_recording(log->bytes, opened)) {
            past_limit = recording::frame_past_limit(log->bytes, opened);
            return nullptr;
        }
        log->bytes = std::move(opened);
    }
    std::vector<recording::Cgr1Record> records;
    if (!recording::parse_cgr1(log->bytes, records, &log->header))
        return nullptr;
    auto us = log->header.started_ms * 1000;
    for (const auto& record : records) {
        us += record.delta;
        log->payloads.push_back({us, 0, record.direction, record.payload});
        log->chunk_bytes += game_file::chunk_header_bytes + record.payload.size();
    }
    return log;
}

/// Opens the folder's other logs of a game behind its first one.
/// @return what they all hold when that is more than kLogsLimit; no limit otherwise
recording::PastLimit
add_logs_of_game(const std::filesystem::path& first, std::vector<std::unique_ptr<Log>>& logs) {
    const auto game = logs.front()->header.game;
    // A refused game's total can pass 4 GB even on a machine with smaller addresses.
    uint64_t held = logs.front()->chunk_bytes;
    std::vector<std::filesystem::path> paths;
    std::error_code error;
    for (std::filesystem::directory_iterator it(first.parent_path(), error), end;
         !error && it != end;
         it.increment(error)) {
        std::error_code fault;
        if (ends_in(it->path(), oa::platform::path_to_utf8(first.extension())) &&
            it->path() != first && it->is_regular_file(fault))
            paths.push_back(it->path());
    }
    std::ranges::sort(paths);
    for (const auto& path : paths) {
        recording::PastLimit past_limit;
        auto log = read_log(path, past_limit);
        if (!log || game.empty() || log->header.game != game)
            continue;
        held += log->chunk_bytes;
        // Past the limit the other logs are only counted.
        if (held <= kLogsLimit)
            logs.push_back(std::move(log));
    }
    if (held > kLogsLimit)
        return {.size = held, .limit = kLogsLimit};
    return {};
}

} // namespace

bool relay_log(const std::filesystem::path& file) {
    return ends_in(file, ".cgr1");
}

Import import_relay_log(
    const std::filesystem::path& path, std::string_view engine, const std::filesystem::path& into
) {
    Import result;
    auto file = into;
    if (file.empty()) {
        file = path;
        file.replace_extension(extension);
    }
    std::error_code error;
    if (into.empty() && std::filesystem::is_regular_file(file, error)) {
        result.file = std::move(file);
        return result;
    }
    auto first = read_log(path, result.past_limit);
    if (!first) {
        result.problem = result.past_limit.limit != 0 ? recording::kRecordingTooLarge
                                                      : "The recording could not be read.";
        return result;
    }
    std::vector<std::unique_ptr<Log>> logs;
    logs.push_back(std::move(first));
    result.past_limit = add_logs_of_game(path, logs);
    if (result.past_limit.limit != 0) {
        // This file fits, but not with the other players' logs.
        result.problem = "This replay's recording is too long to play.";
        return result;
    }
    result.logs = logs.size();

    // Each player's records come from the log that holds the most of them.
    struct Source {
        std::size_t log{};
        std::size_t payloads{};
    };

    std::map<uint32_t, Source> sources;
    for (std::size_t at = 0; at < logs.size(); ++at) {
        std::map<uint32_t, std::size_t> held;
        for (auto& payload : logs[at]->payloads) {
            payload.sender = payload_sender(payload.bytes);
            ++held[payload.sender];
        }
        for (const auto& [sender, count] : held)
            if (count > sources[sender].payloads)
                sources[sender] = {at, count};
    }
    std::vector<Payload> joined;
    for (std::size_t at = 0; at < logs.size(); ++at)
        for (const auto& payload : logs[at]->payloads)
            // A session message names no sender and may name a player: keep every log's.
            if (payload.sender == 0 || sources[payload.sender].log == at)
                joined.push_back(payload);
    std::ranges::stable_sort(joined, {}, &Payload::us);

    const auto& header = logs.front()->header;
    auto started_ms = header.started_ms;
    for (const auto& log : logs)
        started_ms = std::min(started_ms, log->header.started_ms);
    std::vector<uint8_t> start;
    game_file::put_header(
        {.started_ms = started_ms,
         .map = {},
         .game = header.game,
         .player = header.player,
         .mod = {},
         .engine = std::string(engine)},
        start
    );

    // Written beside it under another name first, so a cut write is never listed.
    auto partial = file;
    partial += ".part";
    const auto write = [&](std::span<const uint8_t> players, std::span<const uint8_t> end) {
        std::ofstream out(partial, std::ios::binary | std::ios::trunc);
        const auto put = [&](std::span<const uint8_t> bytes) {
            out.write(
                reinterpret_cast<const char*>(bytes.data()),
                static_cast<std::streamsize>(bytes.size())
            );
        };
        put(start);
        put(players);
        std::vector<uint8_t> piece;
        for (const auto& payload : joined) {
            game_file::put_chunk(
                {.kind = game_file::ChunkKind::relayed,
                 .direction = payload.direction,
                 .ms = static_cast<uint32_t>(payload.us / 1000 - started_ms),
                 .payload = payload.bytes},
                piece
            );
            if (piece.size() >= kWritePiece) {
                put(piece);
                piece.clear();
            }
        }
        put(piece);
        put(end);
        out.close();
        return static_cast<bool>(out);
    };
    bool written = write({}, {});
    if (written) {
        // Reading it once gives the players and the last tick, which the list shows.
        uint32_t last_tick = 0;
        const auto read = recording::each_record(partial, [&](const recording::Record& record) {
            last_tick = std::max(last_tick, record.tick);
            return true;
        });
        if (!read.acceptable()) {
            std::filesystem::remove(partial, error);
            result.problem =
                read.problem.empty() ? "The recording could not be read." : read.problem;
            result.past_limit = read.past_limit;
            return result;
        }
        std::vector<uint8_t> players;
        for (const auto& player : read.named) {
            const auto payload = game_file::player_payload(player.id, player.name);
            game_file::put_chunk(
                {.kind = game_file::ChunkKind::player, .payload = payload}, players
            );
        }
        std::vector<uint8_t> end;
        game_file::put_chunk({.kind = game_file::ChunkKind::end, .tick = last_tick}, end);
        written = write(players, end);
    }
    if (written)
        std::filesystem::rename(partial, file, error);
    if (!written || error) {
        std::filesystem::remove(partial, error);
        result.problem = into.empty() ? "The recording could not be written beside the log."
                                      : "The recording could not be written.";
        return result;
    }
    result.file = std::move(file);
    return result;
}

} // namespace oa::kingdoms::session::recorder
