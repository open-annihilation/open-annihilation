// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Records the datagrams of a real game again and reads them back. The game is
// the corpus's relay game, whose two logs hold one player's datagrams each.
// Every expected record is the one the logs themselves hold.

#include "oa/data/replays/interface_words.hpp"
#include "oa/kingdoms/session/demo.hpp"
#include "oa/kingdoms/session/recorder.hpp"
#include "oa/kingdoms/session/recording.hpp"
#include "oa/kingdoms/session/recording/game_file.hpp"
#include "oa/kingdoms/session/recording/recording_walk.hpp"

#include "oa/base/bytes.hpp"
#include "oa/base/zstd/zstd.hpp"
#include "oa/test/check.hpp"
#include "oa/test/game_data.hpp"
#include "oa/test/scratch_directory.hpp"
#include "relay_datagrams.hpp"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#if !defined(_WIN32)
#include <csignal>
#include <sys/resource.h>
#endif

namespace {

namespace recorder = oa::kingdoms::session::recorder;
namespace recording = oa::kingdoms::session::recording;
namespace game_file = recording::game_file;
namespace fs = std::filesystem;
using oa::test::relay::datagrams;
using oa::test::relay::read_bytes;

constexpr const char* kGame = "513a65dedcef72";
constexpr const char* kEngine = "0.0.0";

void write_bytes(const fs::path& path, std::span<const uint8_t> bytes) {
    std::ofstream out(path, std::ios::binary);
    out.write(
        reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size())
    );
}

/// Every record of each sender, in order, with the tick it was sent on.
struct Heard {
    std::map<uint32_t, std::vector<std::vector<uint8_t>>> records;
    std::map<uint32_t, std::vector<uint32_t>> ticks;
    std::map<uint32_t, uint8_t> directions;
    recording::Read read{};
};

Heard hear(const fs::path& path) {
    Heard heard;
    heard.read = recording::each_record(path, [&](const recording::Record& record) {
        heard.records[record.sender].emplace_back(record.bytes.begin(), record.bytes.end());
        heard.ticks[record.sender].push_back(record.tick);
        heard.directions[record.sender] = record.direction;
        return true;
    });
    return heard;
}

struct Logs {
    fs::path steve, second;
    Heard from_steve, from_second;
};

/// Both players' records reach the file once each, in order and unchanged.
void check_holds_both(const Heard& heard, const Logs& logs) {
    OA_CHECK(heard.read.acceptable());
    OA_CHECK(heard.read.kind == recording::Kind::game);
    OA_CHECK(heard.records.size() == 2);
    for (const auto* log : {&logs.from_steve, &logs.from_second})
        for (const auto& [sender, records] : log->records) {
            const auto at = heard.records.find(sender);
            OA_CHECK(at != heard.records.end());
            if (at == heard.records.end())
                continue;
            OA_CHECK(at->second == records);
            OA_CHECK(heard.ticks.at(sender) == log->ticks.at(sender));
        }
}

/// The time now, in milliseconds since 1970.
uint64_t now_ms() {
    const auto since = std::chrono::system_clock::now().time_since_epoch();
    return static_cast<uint64_t>(
        std::chrono::duration_cast<std::chrono::milliseconds>(since).count()
    );
}

void recorded_game_reads_back(const Logs& logs, const fs::path& folder) {
    const auto sent = datagrams(logs.steve);
    const auto received = datagrams(logs.second);
    OA_CHECK(!sent.empty() && !received.empty());
    const auto file = folder / "new folder" / "game.tkd";
    constexpr uint32_t last = 4000;
    const auto before = now_ms();
    {
        recorder::Recorder kept;
        // What passed in the room goes to the file once it is named.
        const auto half = sent.size() / 2;
        for (std::size_t i = 0; i < half; ++i)
            kept.sent(0, sent[i].from, sent[i].to, sent[i].sealed);
        OA_CHECK(!fs::exists(file));
        const std::vector<recording::NamedPlayer> players{
            {sent.front().from, logs.from_steve.read.player},
            {received.front().from, logs.from_second.read.player}
        };
        const game_file::Header header{
            .started_ms = 0,
            .map = "Athri Cay",
            .game = {},
            .player = logs.from_steve.read.player,
            .mod = "a-mod",
            .engine = kEngine
        };
        OA_CHECK(kept.open(header, players, file).empty());
        OA_CHECK(kept.file() == file);
        for (std::size_t i = half; i < sent.size(); ++i)
            kept.sent(1, sent[i].from, sent[i].to, sent[i].sealed);
        for (const auto& datagram : received)
            kept.received(1, datagram.from, datagram.to, datagram.sealed);
        kept.input(2, {.kind = recorder::InputKind::press, .x = 5, .y = 6});
        kept.left(3, received.front().from);
        kept.finish(last);
        // Nothing follows the end of the game.
        kept.left(last, sent.front().from);
    }
    const auto heard = hear(file);
    check_holds_both(heard, logs);
    OA_CHECK(heard.directions.at(sent.front().from) == 0);
    OA_CHECK(heard.directions.at(received.front().from) == 1);
    OA_CHECK(heard.read.map == "Athri Cay" && heard.read.mod == "a-mod");
    OA_CHECK(!heard.read.relayed && !heard.read.sent_only);
    OA_CHECK(heard.read.left.size() == 1);
    if (!heard.read.left.empty())
        OA_CHECK(heard.read.left[0].id == received.front().from && heard.read.left[0].tick == 3);

    recording::Summary summary;
    OA_CHECK(recording::summarise_game(file, summary));
    OA_CHECK(summary.map == "Athri Cay" && summary.refusal.empty() && !summary.relayed);
    OA_CHECK(summary.players == logs.from_steve.read.player + ", " + logs.from_second.read.player);
    OA_CHECK(summary.length == std::to_string(last) + " ticks");
    OA_CHECK(summary.end_tick == last && summary.mod == "a-mod");
    // The recorder writes when it began, whatever the header it was given says.
    OA_CHECK(summary.started_ms >= before && summary.started_ms <= now_ms());

    // Playback hears which mod the game was played with.
    const auto watch = oa::kingdoms::session::demo::prepare_watch(file);
    OA_CHECK(watch.problem.empty() && watch.names_mod && watch.mod == "a-mod");

    // A crash leaves the file without its end, perhaps inside a chunk.
    auto bytes = read_bytes(file);
    const auto cut_path = folder / "cut.tkd";
    write_bytes(cut_path, std::span(bytes).first(bytes.size() - 20));
    const auto cut = hear(cut_path);
    OA_CHECK(cut.read.acceptable() && cut.read.records == heard.read.records);

    // Every place a header can stop is refused, never read past.
    game_file::Header header;
    std::size_t start = 0;
    OA_CHECK(game_file::take_header(bytes, header, start) == nullptr);
    std::size_t whole = 0;
    OA_CHECK(game_file::take_header(std::span(bytes).first(start), header, whole) == nullptr);
    OA_CHECK(whole == start);
    for (std::size_t size = 0; size < start; ++size) {
        std::size_t at = 0;
        OA_CHECK(game_file::take_header(std::span(bytes).first(size), header, at) != nullptr);
    }
    // A chunk that claims more than one may hold.
    auto bad = bytes;
    std::fill_n(bad.begin() + static_cast<std::ptrdiff_t>(start) + 12, 4, uint8_t{0xff});
    write_bytes(cut_path, bad);
    OA_CHECK(!recording::read_file(cut_path).acceptable());
    // A file of a later version says so, on the list and when watched.
    auto newer = bytes;
    ++newer[4];
    write_bytes(cut_path, newer);
    const auto refused = recording::read_file(cut_path);
    OA_CHECK(!refused.acceptable());
    OA_CHECK(refused.problem == oa::data::replays::recording_newer);
    recording::Summary later;
    OA_CHECK(recording::summarise_game(cut_path, later) && later.refusal == refused.problem);
    // Any other file is left to the other readers.
    OA_CHECK(!recording::summarise_game(logs.steve, later));
}

/// The bytes are the ones docs/kingdoms/recordings.md describes.
void the_file_is_as_documented(const fs::path& folder) {
    std::vector<uint8_t> header;
    game_file::put_header(
        {.started_ms = 0x0807060504030201,
         .map = "Cay",
         .game = "",
         .player = "Ada",
         .mod = "",
         .engine = "1"},
        header
    );
    OA_CHECK(
        (header == std::vector<uint8_t>{'T', 'K', 'D', '1', 1,   0,   33, 0,   1,   2,   3,
                                        4,   5,   6,   7,   8,   3,   0,  'C', 'a', 'y', 0,
                                        0,   3,   0,   'A', 'd', 'a', 0,  0,   1,   0,   '1'})
    );
    // A text stops at 1024 bytes.
    std::vector<uint8_t> cut;
    game_file::put_header(
        {.started_ms = {},
         .map = std::string(2000, 'm'),
         .game = {},
         .player = {},
         .mod = {},
         .engine = {}},
        cut
    );
    OA_CHECK(cut.size() == 16 + 5 * 2 + 1024);
    std::vector<uint8_t> chunk;
    game_file::put_chunk(
        {.kind = game_file::ChunkKind::player,
         .ms = 0x04030201,
         .tick = 0x08070605,
         .payload = game_file::player_payload(0x0d0c0b0a, "Bo")},
        chunk
    );
    OA_CHECK((chunk == std::vector<uint8_t>{1, 0, 0, 0, 1, 2,  3,  4,  5,  6,   7,
                                            8, 6, 0, 0, 0, 10, 11, 12, 13, 'B', 'o'}));

    // Both kinds of input, each field in its place.
    const auto file = folder / "inputs.tkd";
    {
        recorder::Recorder kept;
        OA_CHECK(kept.open({}, {}, file).empty());
        kept.input(
            9,
            {.kind = recorder::InputKind::press,
             .flags = recorder::input_flag::shift | recorder::input_flag::primary |
                      recorder::input_flag::double_click,
             .x = 258,
             .y = 3,
             .view_x = 4,
             .view_y = -1}
        );
        kept.input(
            10, {.kind = recorder::InputKind::key_down, .scancode = 260, .key = 97, .notches = 1.0f}
        );
        kept.finish(11);
    }
    const auto bytes = read_bytes(file);
    game_file::Header read;
    std::size_t at = 0;
    OA_CHECK(game_file::take_header(bytes, read, at) == nullptr);
    game_file::Chunk input;
    OA_CHECK(game_file::next_chunk(bytes, at, input) == game_file::Next::chunk);
    OA_CHECK(input.kind == game_file::ChunkKind::input && input.tick == 9);
    const std::vector<uint8_t> press{1, 28, 0, 0, 0, 0, 0,   0,   2,   1,   0, 0, 3, 0,
                                     0, 0,  4, 0, 0, 0, 255, 255, 255, 255, 0, 0, 0, 0};
    OA_CHECK(std::ranges::equal(input.payload, press));
    OA_CHECK(game_file::next_chunk(bytes, at, input) == game_file::Next::chunk);
    const std::vector<uint8_t> key{3, 0, 4, 1, 97, 0, 0, 0, 0, 0, 0, 0, 0,   0,
                                   0, 0, 0, 0, 0,  0, 0, 0, 0, 0, 0, 0, 128, 63};
    OA_CHECK(std::ranges::equal(input.payload, key));
    OA_CHECK(game_file::next_chunk(bytes, at, input) == game_file::Next::chunk);
    OA_CHECK(input.kind == game_file::ChunkKind::end && input.tick == 11);
    OA_CHECK(game_file::next_chunk(bytes, at, input) == game_file::Next::end);
}

/// A file that holds its mark alone is still known for what it was.
void marks_alone_are_refused(const fs::path& folder) {
    const auto file = folder / "mark";
    const auto read = [&](std::vector<uint8_t> mark) {
        write_bytes(file, mark);
        return recording::read_file(file);
    };
    const auto game = read({'T', 'K', 'D', '1'});
    OA_CHECK(game.kind == recording::Kind::game && !game.acceptable());
    const auto relay = read({'C', 'G', 'R', '1'});
    OA_CHECK(relay.kind == recording::Kind::relay && !relay.acceptable());
    const auto packed = read({0x28, 0xb5, 0x2f, 0xfd});
    OA_CHECK(packed.kind == recording::Kind::relay && !packed.acceptable());
    OA_CHECK(read({0x28, 0xb5, 0x2f, 0}).kind == recording::Kind::unrecognized);
    // A file past the limit is refused unread, even a recorded game.
    OA_CHECK(read({'T', 'K', 'D', '1'}).kind == recording::Kind::game);
    fs::resize_file(file, (uintmax_t{512} << 20) + 1);
    const auto huge = recording::read_file(file);
    OA_CHECK(huge.kind == recording::Kind::unrecognized && !huge.problem.empty());
    OA_CHECK(huge.past_limit.size == (uintmax_t{512} << 20) + 1);
    OA_CHECK(huge.past_limit.limit == uintmax_t{512} << 20);
    // One of the limit's size is opened. So is a relay log of its own limit.
    fs::resize_file(file, uintmax_t{512} << 20);
    OA_CHECK(recording::read_file(file).kind == recording::Kind::game);
    OA_CHECK(read({'C', 'G', 'R', '1'}).kind == recording::Kind::relay);
    fs::resize_file(file, uintmax_t{64} << 20);
    OA_CHECK(recording::read_file(file).kind == recording::Kind::relay);
    fs::resize_file(file, (uintmax_t{64} << 20) + 1);
    OA_CHECK(recording::read_file(file).kind == recording::Kind::unrecognized);
    fs::remove(file);
}

/// A relay log of the limit's size is imported, and a longer one is not.
void the_longest_log_is_imported(const fs::path& folder) {
    // A header that names nothing, then the largest payloads, and one for the rest.
    std::vector<uint8_t> log{'C', 'G', 'R', '1', 1};
    log.resize(28);
    constexpr std::size_t limit = std::size_t{64} << 20;
    constexpr std::size_t record_bytes = 8;
    while (log.size() < limit) {
        // The last two share what is left, so that each has room for its own start.
        auto size = limit - log.size() - record_bytes;
        if (size > UINT16_MAX)
            size = std::min<std::size_t>(size / 2, UINT16_MAX);
        const auto at = log.size();
        log.resize(at + record_bytes + size);
        oa::base::bytes::store_le16(log.data() + at + 6, static_cast<uint16_t>(size));
    }
    OA_CHECK(log.size() == limit);
    const auto path = folder / "longest.cgr1";
    write_bytes(path, log);
    const auto made = recorder::import_relay_log(path, kEngine);
    OA_CHECK(made.problem.empty() && made.logs == 1);
    fs::remove(made.file);
    // A damaged frame naming exactly the limit is unreadable, not too large.
    std::vector<uint8_t> packed(oa::base::zstd::compress_bound(log.size()));
    packed.resize(oa::base::zstd::compress(log, 1, packed).bytes);
    packed.pop_back();
    write_bytes(path, packed);
    const auto damaged = recorder::import_relay_log(path, kEngine);
    OA_CHECK(damaged.problem == "The recording could not be read.");
    OA_CHECK(damaged.past_limit.limit == 0);
    OA_CHECK(recording::read_file(path).past_limit.limit == 0);
    fs::resize_file(path, limit + 1);
    OA_CHECK(!recorder::import_relay_log(path, kEngine).problem.empty());
    fs::remove(path);
}

/// The logs of one game are joined as long as they do not hold too much together. A log
/// too large by itself is refused for that, compressed or not.
void logs_too_large_together_are_refused(const fs::path& folder) {
    fs::create_directory(folder);
    // One game's id, then the largest payloads: 60 MB of them in each log.
    std::vector<uint8_t> log{'C', 'G', 'R', '1', 1, 0, 0, 0, 4};
    log.resize(28);
    log.insert(log.end(), {'g', 'a', 'm', 'e'});
    constexpr std::size_t payloads = 960;
    constexpr std::size_t record_bytes = 8;
    for (std::size_t i = 0; i < payloads; ++i) {
        const auto at = log.size();
        log.resize(at + record_bytes + UINT16_MAX);
        oa::base::bytes::store_le16(log.data() + at + 6, UINT16_MAX);
    }
    write_bytes(folder / "first.cgr1", log);
    const auto add = [&](const char* name) {
        std::error_code failed;
        fs::create_hard_link(folder / "first.cgr1", folder / name, failed);
        if (failed)
            write_bytes(folder / name, log);
    };
    add("second.cgr1");
    add("third.cgr1");
    const auto joined = folder / "joined.tkd";
    const auto made = recorder::import_relay_log(folder / "first.cgr1", kEngine, joined);
    OA_CHECK(made.problem.empty() && made.logs == 3);
    fs::remove(joined);
    add("fourth.cgr1");
    add("fifth.cgr1");
    const auto refused = recorder::import_relay_log(folder / "first.cgr1", kEngine, joined);
    OA_CHECK(refused.problem == "This replay's recording is too long to play.");
    // The size and the limit count what the recording would hold of all five logs.
    constexpr std::size_t chunks = payloads * (game_file::chunk_header_bytes + UINT16_MAX);
    OA_CHECK(refused.past_limit.size == 5 * chunks);
    OA_CHECK(refused.past_limit.limit == std::size_t{256} << 20);
    OA_CHECK(refused.file.empty() && !fs::exists(joined));
    OA_CHECK(!fs::exists(folder / "joined.tkd.part"));
    log.resize((std::size_t{64} << 20) + 1);
    std::vector<uint8_t> packed(oa::base::zstd::compress_bound(log.size()));
    packed.resize(oa::base::zstd::compress(log, 1, packed).bytes);
    write_bytes(folder / "large.cgr1", log);
    write_bytes(folder / "packed.cgr1", packed);
    for (const char* name : {"large.cgr1", "packed.cgr1"}) {
        constexpr std::string_view too_large = "This file is too large to be a replay.";
        const auto import = recorder::import_relay_log(folder / name, kEngine, joined);
        const auto read = recording::read_file(folder / name);
        OA_CHECK(import.problem == too_large && read.problem == too_large);
        for (const auto& past : {import.past_limit, read.past_limit}) {
            OA_CHECK(past.size == (std::size_t{64} << 20) + 1);
            OA_CHECK(past.limit == std::size_t{64} << 20);
        }
    }
    fs::remove_all(folder);
}

/// The list shows the players the file names, and the recording player without any.
void the_list_shows_who_played(const fs::path& folder) {
    const auto shown = [&](std::vector<recording::NamedPlayer> players) {
        const auto file = folder / "players.tkd";
        recorder::Recorder kept;
        game_file::Header header;
        header.player = "Ada";
        OA_CHECK(kept.open(header, players, file).empty());
        kept.finish(1);
        recording::Summary summary;
        OA_CHECK(recording::summarise_game(file, summary));
        return summary.players;
    };
    OA_CHECK(shown({}) == "Ada");
    OA_CHECK(shown({{1, "Ada"}, {2, "Bea"}}) == "Ada, Bea");
    OA_CHECK(shown({{1, "Ada"}, {2, "Bea"}, {1, "Ada"}}) == "Ada, Bea");
    OA_CHECK(shown({{2, "Bea"}, {1, ""}}) == "Bea");

    // A file that ends in another chunk has no length to show.
    const auto file = folder / "unfinished.tkd";
    std::vector<uint8_t> bytes;
    game_file::put_header({}, bytes);
    game_file::put_chunk({.kind = game_file::ChunkKind::sent, .tick = 77}, bytes);
    write_bytes(file, bytes);
    recording::Summary summary;
    OA_CHECK(recording::summarise_game(file, summary));
    OA_CHECK(summary.length.empty());
}

/// What a room may hold before its game starts, and what ends a recording.
void a_recording_stops(const fs::path& folder) {
    const auto file = folder / "late.tkd";
    // Sixteen chunks of a mebibyte each, their own headers included.
    const std::vector<uint8_t> sealed(
        (std::size_t{1} << 20) - game_file::chunk_header_bytes - 2 * sizeof(uint32_t)
    );
    recorder::Recorder full;
    recorder::Recorder over;
    for (int i = 0; i < 16; ++i) {
        full.sent(0, 1, 2, sealed);
        over.sent(0, 1, 2, sealed);
    }
    over.left(0, 1);
    OA_CHECK(over.open({}, {}, file) == "The battle room stayed open too long.");
    OA_CHECK(!fs::exists(file));
    OA_CHECK(full.open({}, {}, file).empty());
    // A datagram larger than a chunk is left out.
    full.sent(1, 1, 2, std::vector<uint8_t>(game_file::chunk_limit));
    full.finish(2);
    OA_CHECK(fs::file_size(file) == 26 + (std::size_t{16} << 20) + game_file::chunk_header_bytes);
    // A finished recording is not begun again, and neither is one that failed.
    const auto again = folder / "again.tkd";
    OA_CHECK(!full.open({}, {}, again).empty());
    recorder::Recorder failed;
    OA_CHECK(!failed.open({}, {}, folder).empty());
    OA_CHECK(!failed.open({}, {}, again).empty());
    OA_CHECK(!fs::exists(again));
#if defined(__linux__)
    recorder::Recorder no_room;
    OA_CHECK(no_room.open({}, {}, "/dev/full") == "The file /dev/full could not be written.");
    OA_CHECK(no_room.file().empty());
#endif
}

void relay_logs_join(const Logs& logs, const fs::path& folder) {
    const auto steve = folder / "steve.cgr1";
    const auto second = folder / "second.cgr1";
    fs::copy_file(logs.steve, steve);
    fs::copy_file(logs.second, second);
    // A file that is no log is passed over.
    write_bytes(folder / "other.cgr1", std::vector<uint8_t>{'C', 'G', 'R', '1', 1});
    const auto made = recorder::import_relay_log(steve, kEngine);
    OA_CHECK(made.problem.empty());
    OA_CHECK(made.file == folder / "steve.tkd");
    OA_CHECK(made.logs == 2);
    const auto heard = hear(made.file);
    check_holds_both(heard, logs);
    OA_CHECK(heard.read.relayed && heard.read.game == kGame);
    OA_CHECK(heard.read.player == logs.from_steve.read.player);
    OA_CHECK(!fs::exists(folder / "steve.tkd.part"));

    recording::Summary summary;
    OA_CHECK(recording::summarise_game(made.file, summary));
    OA_CHECK(summary.relayed && summary.game == kGame);
    OA_CHECK(summary.players.find(logs.from_steve.read.player) != std::string::npos);
    OA_CHECK(summary.players.find(logs.from_second.read.player) != std::string::npos);
    OA_CHECK(summary.length == heard.read.length);
    OA_CHECK(heard.read.last_tick != 0 && summary.end_tick == heard.read.last_tick);

    // Written elsewhere it is the same recording, made whatever is there.
    const auto elsewhere = folder / "elsewhere.tkd";
    write_bytes(elsewhere, std::vector<uint8_t>{1, 2, 3});
    const auto moved = recorder::import_relay_log(steve, kEngine, elsewhere);
    OA_CHECK(moved.problem.empty() && moved.file == elsewhere && moved.logs == 2);
    OA_CHECK(read_bytes(elsewhere) == read_bytes(made.file));
    fs::remove(elsewhere);

    // The second time, the recording is used as it is.
    const auto again = recorder::import_relay_log(steve, kEngine);
    OA_CHECK(again.file == made.file && again.logs == 0);
    const auto damaged = recorder::import_relay_log(folder / "other.cgr1", kEngine);
    OA_CHECK(!damaged.problem.empty() && damaged.file.empty());
    OA_CHECK(!fs::exists(folder / "other.tkd"));

    // A folder has the recording's name: nothing is imported or left behind.
    fs::create_directory(folder / "second.tkd");
    const auto blocked = recorder::import_relay_log(second, kEngine);
    OA_CHECK(blocked.problem == "The recording could not be written beside the log.");
    OA_CHECK(blocked.file.empty() && !fs::exists(folder / "second.tkd.part"));
}

/// A log is joined whatever the case of its ending.
void logs_named_in_capitals_join(const Logs& logs, const fs::path& folder) {
    fs::create_directory(folder);
    fs::copy_file(logs.steve, folder / "steve.CGR1");
    fs::copy_file(logs.second, folder / "second.Cgr1");
    const auto made = recorder::import_relay_log(folder / "steve.CGR1", kEngine);
    OA_CHECK(made.problem.empty() && made.logs == 2);
    OA_CHECK(made.file == folder / "steve.tkd");
    check_holds_both(hear(made.file), logs);
}

/// Two logs that hold as many of a player's records: the one asked for gives them, once.
void equal_logs_join(const Logs& logs, const fs::path& folder) {
    constexpr uint32_t hour_ms = 3'600'000;
    std::vector<uint8_t> blob;
    std::vector<recording::Cgr1Record> payloads;
    recording::Cgr1Header header;
    OA_CHECK(recording::inflate_recording(read_bytes(logs.steve), blob));
    OA_CHECK(recording::parse_cgr1(blob, payloads, &header));
    write_bytes(folder / "first.cgr1", blob);
    const auto later = header.started_ms + hour_ms;
    oa::base::bytes::store_le32(blob.data() + 20, static_cast<uint32_t>(later));
    oa::base::bytes::store_le32(blob.data() + 24, static_cast<uint32_t>(later >> 32));
    write_bytes(folder / "later.cgr1", blob);
    const auto made = recorder::import_relay_log(folder / "first.cgr1", kEngine);
    OA_CHECK(made.problem.empty() && made.logs == 2);
    OA_CHECK(hear(made.file).records == logs.from_steve.records);
    const auto bytes = read_bytes(made.file);
    game_file::Header start;
    std::size_t at = 0;
    OA_CHECK(game_file::take_header(bytes, start, at) == nullptr);
    std::size_t early = 0;
    game_file::Chunk chunk;
    while (game_file::next_chunk(bytes, at, chunk) == game_file::Next::chunk)
        early += chunk.kind == game_file::ChunkKind::relayed && chunk.ms < hour_ms;
    OA_CHECK(early == payloads.size());
}

void a_refused_file_stops_the_recording(const fs::path& folder) {
    // A folder in the file's place stops the recording, not the caller.
    recorder::Recorder kept;
    OA_CHECK(!kept.open({}, {}, folder).empty());
    kept.left(1, 1);
    kept.finish(2);
    OA_CHECK(kept.file().empty());
}

#if !defined(_WIN32)
void a_failed_last_write_is_told(const fs::path& folder) {
    // The system lets no file grow past the recording's first bytes, as on a full disk.
    const auto file = folder / "last-write.tkd";
    recorder::Recorder kept;
    OA_CHECK(kept.open({}, {}, file).empty() && kept.problem().empty());
    rlimit before{};
    OA_CHECK(getrlimit(RLIMIT_FSIZE, &before) == 0);
    auto full = before;
    full.rlim_cur = static_cast<rlim_t>(fs::file_size(file));
    const auto handler = std::signal(SIGXFSZ, SIG_IGN);
    OA_CHECK(setrlimit(RLIMIT_FSIZE, &full) == 0);
    kept.finish(2);
    OA_CHECK(setrlimit(RLIMIT_FSIZE, &before) == 0);
    std::signal(SIGXFSZ, handler);
    OA_CHECK(kept.file().empty());
    OA_CHECK(kept.problem().ends_with("last-write.tkd"));
}
#endif

} // namespace

int main() {
    const auto corpus = oa::test::require_kingdoms_corpus_directory("kingdoms recorder corpus");
    Logs logs;
    const auto relay = corpus / "relay" / kGame;
    logs.steve = relay / "513a65dedcef72-steve-out.rec.zst";
    logs.second = relay / "513a65dedcef72-second-out.rec.zst";
    logs.from_steve = hear(logs.steve);
    logs.from_second = hear(logs.second);
    OA_CHECK(logs.from_steve.read.acceptable() && logs.from_second.read.acceptable());
    const auto scratch = oa::test::make_scratch_directory("kingdoms-recorder");
    for (const char* name : {"game", "relay", "equal", "format"})
        fs::create_directory(scratch / name);
    recorded_game_reads_back(logs, scratch / "game");
    relay_logs_join(logs, scratch / "relay");
    logs_named_in_capitals_join(logs, scratch / "capitals");
    equal_logs_join(logs, scratch / "equal");
    a_refused_file_stops_the_recording(scratch / "format");
#if !defined(_WIN32)
    a_failed_last_write_is_told(scratch / "format");
#endif
    the_file_is_as_documented(scratch / "format");
    marks_alone_are_refused(scratch / "format");
    the_longest_log_is_imported(scratch / "format");
    logs_too_large_together_are_refused(scratch / "large");
    the_list_shows_who_played(scratch / "format");
    a_recording_stops(scratch / "format");
    fs::remove_all(scratch);
    return oa::test::check_exit_status();
}
