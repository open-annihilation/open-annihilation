// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Writes a network game to its file as it is played.

#include "oa/kingdoms/session/recorder.hpp"

#include "oa/base/bytes.hpp"
#include "oa/kingdoms/session/recording.hpp"
#include "oa/kingdoms/session/recording/game_file.hpp"
#include "oa/platform/files.hpp"

#include <algorithm>
#include <bit>
#include <system_error>
#include <utility>

namespace oa::kingdoms::session::recorder {
namespace {

namespace game_file = recording::game_file;
using game_file::ChunkKind;

/// The longest a crash can cost: the file is brought up to date this often.
constexpr uint32_t flush_every_ms = 1000;
/// The most a room may hold before its game starts. A longer one is not recorded.
constexpr std::size_t pending_limit = std::size_t{16} << 20;

} // namespace

Recorder::Recorder()
    : began_(std::chrono::steady_clock::now()),
      started_ms_(
          static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::milliseconds>(
                                    std::chrono::system_clock::now().time_since_epoch()
          )
                                    .count())
      ) {
}

Recorder::~Recorder() = default;

void Recorder::put(game_file::Chunk chunk) {
    if (stopped_ || chunk.payload.size() > game_file::chunk_limit)
        return;
    chunk.ms = static_cast<uint32_t>(std::chrono::duration_cast<std::chrono::milliseconds>(
                                         std::chrono::steady_clock::now() - began_
    )
                                         .count());
    game_file::put_chunk(chunk, pending_);
    if (out_.is_open()) {
        const bool due = chunk.ms - flushed_ms_ >= flush_every_ms;
        write(due);
        if (due)
            flushed_ms_ = chunk.ms;
    } else if (pending_.size() > pending_limit) {
        pending_.clear();
        stopped_ = true;
    }
}

void Recorder::write(bool flush) {
    out_.write(
        reinterpret_cast<const char*>(pending_.data()),
        static_cast<std::streamsize>(pending_.size())
    );
    if (flush)
        out_.flush();
    pending_.clear();
    check_written();
}

void Recorder::check_written() {
    if (out_ || !problem_.empty())
        return;
    // A full disk ends the recording, never the game.
    problem_ = oa::platform::path_to_utf8(file_);
    file_.clear();
    stopped_ = true;
}

void Recorder::skirmish(uint32_t tick, uint8_t seat, std::span<const uint8_t> bytes) {
    put(
        {.kind = ChunkKind::skirmish,
         .direction = game_file::skirmish_id(seat),
         .tick = tick,
         .payload = bytes}
    );
}

void Recorder::sent(uint32_t tick, uint32_t from, uint32_t to, std::span<const uint8_t> sealed) {
    const auto payload = game_file::datagram_payload(from, to, sealed);
    put({.kind = ChunkKind::sent, .tick = tick, .payload = payload});
}

void Recorder::received(
    uint32_t tick, uint32_t from, uint32_t to, std::span<const uint8_t> sealed
) {
    const auto payload = game_file::datagram_payload(from, to, sealed);
    put({.kind = ChunkKind::received, .tick = tick, .payload = payload});
}

void Recorder::left(uint32_t tick, uint32_t id) {
    uint8_t payload[sizeof id];
    oa::base::bytes::store_le32(payload, id);
    put({.kind = ChunkKind::left, .tick = tick, .payload = payload});
}

void Recorder::input(uint32_t tick, const Input& input) {
    uint8_t payload[28];
    payload[0] = static_cast<uint8_t>(input.kind);
    payload[1] = input.flags;
    oa::base::bytes::store_le16(payload + 2, input.scancode);
    const uint32_t words[] = {
        static_cast<uint32_t>(input.key),
        static_cast<uint32_t>(input.x),
        static_cast<uint32_t>(input.y),
        static_cast<uint32_t>(input.view_x),
        static_cast<uint32_t>(input.view_y),
        std::bit_cast<uint32_t>(input.notches)
    };
    auto* at = payload + 4;
    for (const auto word : words) {
        oa::base::bytes::store_le32(at, word);
        at += sizeof word;
    }
    put({.kind = ChunkKind::input, .tick = tick, .payload = payload});
}

std::string Recorder::open(
    game_file::Header header,
    std::span<const recording::NamedPlayer> players,
    const std::filesystem::path& file,
    const recording::MutatorSet& mutators
) {
    if (mutators.loadout.size() > game_file::chunk_limit - sizeof(uint32_t))
        return "The mutator loadout is too large to record.";
    if (stopped_)
        return "The battle room stayed open too long.";
    std::error_code error;
    if (file.has_parent_path())
        std::filesystem::create_directories(file.parent_path(), error);
    out_.open(file, std::ios::binary | std::ios::trunc);
    if (!out_) {
        stopped_ = true;
        return "The file " + oa::platform::path_to_utf8(file) + " could not be written.";
    }
    file_ = file;
    header.started_ms = started_ms_;
    std::vector<uint8_t> bytes;
    game_file::put_header(header, bytes);
    for (const auto& player : players) {
        const auto payload = game_file::player_payload(player.id, player.name);
        game_file::put_chunk({.kind = ChunkKind::player, .payload = payload}, bytes);
    }
    if (!mutators.loadout.empty()) {
        std::vector<uint8_t> payload(sizeof(uint32_t));
        oa::base::bytes::store_le32(payload.data(), mutators.seed);
        payload.insert(payload.end(), mutators.loadout.begin(), mutators.loadout.end());
        game_file::put_chunk({.kind = ChunkKind::mutators, .payload = payload}, bytes);
    }
    pending_.insert(pending_.begin(), bytes.begin(), bytes.end());
    write(true);
    return problem_.empty() ? std::string{} : "The file " + problem_ + " could not be written.";
}

void Recorder::finish(uint32_t tick) {
    if (!out_.is_open())
        return;
    put({.kind = ChunkKind::end, .tick = tick});
    out_.close();
    check_written();
    stopped_ = true;
}

} // namespace oa::kingdoms::session::recorder
