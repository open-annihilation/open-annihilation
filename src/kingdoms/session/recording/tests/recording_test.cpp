// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Reads the ten rig streams and the two relay streams. Each path, size and
// digest is the recording's own. The datagram and record totals are the
// counts the transport corpus already pins. Chat's records come from one
// IPv4 source; the other captures yield both. A damaged file is a relay
// log cut short, or one checksummed byte flipped inside a real frame. A
// changed state is a relay log's own state, altered and sealed again.

#include "oa/kingdoms/session/recording.hpp"
#include "oa/kingdoms/session/recording/game_file.hpp"
#include "oa/kingdoms/session/recording/recording_walk.hpp"
#include "packet_capture.hpp"

#include "oa/base/sha256.hpp"
#include "oa/test/check.hpp"
#include "oa/test/game_data.hpp"
#include "oa/test/scratch_directory.hpp"
#include "relay_datagrams.hpp"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace {

namespace recording = oa::kingdoms::session::recording;

constexpr int kCaptureDatagrams = 7844;
constexpr int kCaptureStored = 1000;
constexpr int kCaptureCompressed = 6844;
constexpr int kCaptureIdentical = 3678;
constexpr int kCaptureClearTail = 3166;
constexpr int kCaptureRecords = 43052;

constexpr int kRelayDatagrams = 3224;
constexpr int kRelayStored = 160;
constexpr int kRelayCompressed = 3064;
constexpr int kRelayIdentical = 2539;
constexpr int kRelayClearTail = 525;
constexpr int kRelayRecords = 37724;

/// A datagram's sequence number comes before its records.
constexpr std::size_t kFrameHeader = 4;
/// Where a plain state's type number starts, in bytes.
constexpr std::size_t kTypeAt = 9;
/// Bits of the relay game's type numbers.
constexpr std::size_t kTypeBits = 7;
/// Bytes of a carried unit's state in the relay game. No other state is as long.
constexpr std::size_t kCarriedState = 44;
/// The carrier's slot, in bits: after the type number, the dying bit, the position, the angles,
/// the speed, the layer and the carried bit.
constexpr std::size_t kCarrierSlotAt = kTypeAt * 8 + kTypeBits + 1 + 3 * 16 + 3 * 8 + 8 + 2 + 1;
constexpr std::size_t kCarrierSlotBits = 15;

constexpr uint8_t kShaped[] = {0x0c, 0x0e, 0x12, 0x16, 0x17, 0x19, 0x1a, 0x1f};

constexpr uint8_t kNewTypes[] = {0x07, 0x08, 0x09, 0x0b, 0x0d, 0x0f, 0x10, 0x11, 0x18, 0x25, 0x2c};

struct Pin {
    const char* path{};
    int bytes{};
    const char* digest{};
    /// Record count for this file. The ten captures sum to kCaptureRecords.
    int records{};
    bool relay{};
};

constexpr Pin kStreams[] = {
    {"captures/2026-12-12-two-client-tcp/host.pcap",
     118843,
     "a44d3c6ead0e30992da37e5280ec5a396805d70191f9aa16b392bb77e017fc08",
     4239,
     false},
    {"captures/2026-12-12-two-client-tcp/join.pcap",
     114464,
     "ca429b94a72db32d16e9c27f35a1f9fd471d7a4e90c63312d177bb71f68555a1",
     4221,
     false},
    {"captures/two-player-aramon/host.pcap",
     112301,
     "2c01ab99c40848b81b1d810a3b0a75a21f4f6c23fa8d2055bb939b3d88836725",
     4219,
     false},
    {"captures/two-player-aramon/join.pcap",
     114494,
     "12a87ea1fad6d1c89846dc1d84779ee22944a769d417d276ebb724a25700324d",
     4243,
     false},
    {"captures/password/host.pcap",
     128515,
     "1c23931102aa516c072abea66268e8b74afb11b88a6e88388f2b628e0955e462",
     4160,
     false},
    {"captures/password/join.pcap",
     158567,
     "146f39dc8e10e7271b5f384b915d8d28e18bc1703bf9c5d5cf9bace0698a0dc2",
     5388,
     false},
    {"captures/chat/host.pcap",
     116399,
     "1b654ef6ff8a75e8319637d987efcb9ead4f6ce7d2affa78aa62ba57d706ae8d",
     4077,
     false},
    {"captures/chat/join.pcap",
     117230,
     "1692b72ded2ed981a126345c5c74dfe1a39ff254b4666c5730e23462d4220564",
     4101,
     false},
    {"captures/team-change/host.pcap",
     117598,
     "a71f93a5f03765bfdaa21db338bbd5b39bae4681f0a50c4b10f811b436ee3a79",
     4190,
     false},
    {"captures/team-change/join.pcap",
     118521,
     "747904d32e07f92f2f90be2b2b527bb8830b303dc873732af35a77ee2d8538f7",
     4214,
     false},
    {"relay/513a65dedcef72/513a65dedcef72-steve-out.rec.zst",
     165110,
     "6294c6105c3c47a50b859bd88cbcb45455581a0d65a3a1513bd6e9af9d310443",
     19051,
     true},
    {"relay/513a65dedcef72/513a65dedcef72-second-out.rec.zst",
     72024,
     "1373a7b5ef77917726df04232503baa0004cf4a613131e18f728236d2caa2152",
     18673,
     true},
};

struct Totals {
    int datagrams{};
    int stored{};
    int compressed{};
    int identical{};
    int clear_tails{};
    int records{};
    int files{};
    int checked[recording::type_slots]{};
    int deltas{};
    std::size_t bytes{};
    std::size_t checked_bytes{};
    std::size_t shaped_bytes{};
};

bool digest_matches(std::span<const uint8_t> bytes, const char* digest) {
    oa::base::sha256::Hasher hasher;
    oa::base::sha256::update(hasher, bytes);
    const auto hex = oa::base::sha256::to_hex(oa::base::sha256::finish(hasher));
    return std::memcmp(hex.data(), digest, hex.size()) == 0;
}

std::vector<uint8_t> read_bytes(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), {}};
}

bool shaped_type(uint8_t type) {
    for (const auto item : kShaped)
        if (item == type)
            return true;
    return false;
}

void add_totals(Totals& totals, const recording::Read& read) {
    totals.datagrams += read.datagrams;
    totals.stored += read.stored;
    totals.compressed += read.compressed;
    totals.identical += read.identical;
    totals.clear_tails += read.clear_tails;
    totals.records += read.records;
    ++totals.files;
}

/// Compares the real writer output against a damaged copy of its captured input.
void check_offset(recording::Record record) {
    std::vector<uint8_t> changed(record.bytes.begin(), record.bytes.end());
    const auto offset = changed.size() - 1;
    changed[offset] ^= 1;
    record.bytes = changed;
    OA_CHECK(record.rewrite_problem().ends_with("byte offset " + std::to_string(offset) + "."));
}

void check_one(
    const std::filesystem::path& path,
    const Pin& pin,
    Totals& capture,
    Totals& relay,
    bool seen[],
    bool& saw_direction_zero,
    bool& saw_direction_one
) {
    const auto bytes = read_bytes(path);
    OA_CHECK(static_cast<int>(bytes.size()) == pin.bytes);
    OA_CHECK(digest_matches(bytes, pin.digest));
    bool direction_zero = false;
    bool direction_one = false;
    bool seated = false;
    bool open_seat = false;
    auto& totals = pin.relay ? relay : capture;
    int expected[recording::type_slots]{};
    std::optional<oa::test::capture::Recording> made;
    if (!pin.relay)
        made.emplace(path);
    const auto& file = made ? made->file() : path;
    const auto read = recording::each_record(file, [&](const recording::Record& record) {
        direction_zero = direction_zero || record.direction == 0;
        direction_one = direction_one || record.direction == 1;
        seated = seated || (record.seat >= 0 && record.seat < 10);
        open_seat = open_seat || record.seat == -1;
        OA_CHECK(!record.bytes.empty());
        const auto body = record.bytes;
        const auto type = body.front();
        totals.bytes += body.size();
        const bool shaped = shaped_type(type);
        if (shaped)
            totals.shaped_bytes += body.size();
        if (!shaped && std::ranges::find(kNewTypes, type) == std::end(kNewTypes)) {
            OA_CHECK(record.rewritten.empty());
            return true;
        }
        // The first index of a plain state is the end of the movement list.
        if (type == 0x2c && (body.size() < 9 || body[7] != 0xff || body[8] != 0xff)) {
            OA_CHECK(record.rewritten.empty());
            ++totals.deltas;
            return true;
        }
        ++expected[type];
        OA_CHECK(std::ranges::equal(record.rewritten, body));
        if (!shaped && totals.checked[type] == 0)
            check_offset(record);
        ++totals.checked[type];
        totals.checked_bytes += record.rewritten.size();
        return true;
    });
    if (!read.problem.empty())
        std::fprintf(stderr, "%s: %s\n", pin.path, read.problem.c_str());
    std::string owed_counts;
    for (std::size_t type = 0; type < recording::type_slots; ++type) {
        if (read.owed_type[type] == 0)
            continue;
        seen[type] = true;
        char piece[16];
        std::snprintf(
            piece, sizeof piece, " %02x:%d", static_cast<unsigned>(type), read.owed_type[type]
        );
        owed_counts += piece;
    }
    std::printf(
        "PIN %s records %d datagrams %d stored %d compressed %d identical %d clear-tail %d "
        "rewritten %d owed %d unknown %d dir %d/%d seat %d\n",
        pin.path,
        read.records,
        read.datagrams,
        read.stored,
        read.compressed,
        read.identical,
        read.clear_tails,
        read.rewritten,
        read.owed,
        read.unknown,
        direction_zero ? 1 : 0,
        direction_one ? 1 : 0,
        seated ? 1 : 0
    );
    std::printf("OWED %s%s\n", pin.path, owed_counts.c_str());
    std::fflush(stdout);
    OA_CHECK(read.kind == (pin.relay ? recording::Kind::relay : recording::Kind::game));
    OA_CHECK(read.sent_only == pin.relay);
    OA_CHECK(read.acceptable());
    OA_CHECK(read.unknown == 0);
    OA_CHECK(read.tails == 0);
    OA_CHECK(read.open_failures == 0);
    OA_CHECK(read.datagram_failures == 0);
    OA_CHECK(read.mismatches == 0);
    OA_CHECK(read.problem.empty());
    OA_CHECK(read.records == pin.records);
    OA_CHECK(read.rewritten + read.owed == read.records);
    OA_CHECK(read.identical + read.clear_tails == read.compressed);
    for (std::size_t type = 0; type < recording::type_slots; ++type) {
        OA_CHECK(read.rewritten_type[type] == expected[type]);
        OA_CHECK(read.owed_type[type] == read.by_type[type] - expected[type]);
    }
    if (pin.relay) {
        OA_CHECK(!read.player.empty());
        // The log names its own player alone.
        OA_CHECK(read.named.size() == 1 && read.named[0].name == read.player);
        add_totals(relay, read);
    } else {
        OA_CHECK(read.player.empty());
        // The host creates its own player before the guest joins.
        OA_CHECK(read.named.size() == 2);
        if (read.named.size() == 2) {
            OA_CHECK(read.named[0].name == "Host");
            OA_CHECK(read.named[1].name == "Join");
            OA_CHECK(read.named[0].id != read.named[1].id);
        }
        saw_direction_zero = saw_direction_zero || direction_zero;
        saw_direction_one = saw_direction_one || direction_one;
        add_totals(capture, read);
    }
    if (read.by_type[0x1c] > 0)
        OA_CHECK(seated);
    else
        OA_CHECK(!seated && open_seat);
    if (read.by_type[0x2c] > 0)
        OA_CHECK(read.length.size() >= 6 && read.length.ends_with(" ticks"));
    const auto choice = recording::play_choice(read);
    OA_CHECK(!choice.stop);
    OA_CHECK(choice.line.find(std::to_string(read.records)) != std::string::npos);
    std::string players;
    std::string length;
    std::string refusal;
    recording::describe_recording(read, players, length, refusal);
    OA_CHECK(length == read.length);
    OA_CHECK(refusal.empty());
    if (pin.relay)
        OA_CHECK(players == read.player);
    else
        OA_CHECK(players == "Host, Join");
}

void write_bytes(const std::filesystem::path& path, std::span<const uint8_t> bytes) {
    std::ofstream out(path, std::ios::binary);
    out.write(
        reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size())
    );
}

void check_damaged(const std::filesystem::path& log, const std::filesystem::path& capture) {
    const auto scratch = oa::test::make_scratch_directory("kingdoms-recording");
    std::vector<uint8_t> bytes;
    OA_CHECK(recording::inflate_recording(read_bytes(log), bytes));
    const auto whole = scratch / "whole.cgr1";
    write_bytes(whole, bytes);
    uint64_t frame_at = 0;
    uint32_t frame_size = 0;
    const auto read = recording::each_record(whole, [&](const recording::Record& record) {
        if (frame_size == 0 && record.frame_size > 8) {
            frame_at = record.frame_at;
            frame_size = record.frame_size;
        }
        return frame_size == 0;
    });
    OA_CHECK(read.acceptable());
    OA_CHECK(frame_size > 8);
    OA_CHECK(frame_at + 8 < bytes.size());

    const auto short_path = scratch / "short.cgr1";
    write_bytes(short_path, std::span(bytes).first(static_cast<std::size_t>(frame_at) + 4));
    const auto shortened = recording::read_file(short_path);
    OA_CHECK(shortened.kind == recording::Kind::relay);
    OA_CHECK(!shortened.acceptable());
    OA_CHECK(shortened.problem == "The recording is incomplete.");
    OA_CHECK(recording::play_choice(shortened).stop);

    // Byte 3 is the first sealed body byte. The checksum covers it. The last three
    // bytes are the clear tail, which the checksum does not cover.
    auto flipped = bytes;
    flipped[static_cast<std::size_t>(frame_at) + 3] ^= 1;
    const auto flipped_path = scratch / "flipped.cgr1";
    write_bytes(flipped_path, flipped);
    const auto damaged = recording::read_file(flipped_path);
    OA_CHECK(damaged.kind == recording::Kind::relay);
    OA_CHECK(!damaged.acceptable());
    OA_CHECK(damaged.open_failures > 0);
    OA_CHECK(damaged.problem == "The recording has a message that does not open.");
    OA_CHECK(recording::play_choice(damaged).stop);

    const auto plain = scratch / "note.txt";
    {
        std::ofstream out(plain);
        out << "not a recording\n";
    }
    // The game reads no packet capture, only the recording one is made into.
    for (const auto& path : {plain, capture}) {
        const auto other = recording::read_file(path);
        OA_CHECK(other.kind == recording::Kind::unrecognized);
        OA_CHECK(!recording::play_choice(other).stop);
    }
    std::filesystem::remove_all(scratch);
}

/// Records a relay log again as the engine's own file and reads it. `edit` is given each
/// opened datagram that starts with a plain state until it returns true.
template <class Edit>
recording::Read
read_changed(const std::filesystem::path& log, const char* mod, uint32_t& sequence, Edit edit) {
    namespace game_file = recording::game_file;
    std::vector<uint8_t> file;
    game_file::Header header;
    header.mod = mod;
    game_file::put_header(header, file);
    recording::Frames frames;
    std::vector<uint8_t> clear;
    bool changed = false;
    for (auto& datagram : oa::test::relay::datagrams(log)) {
        if (!changed && frames.open(datagram.sealed, clear)) {
            const auto state = std::span(clear).subspan(kFrameHeader);
            if (state.size() > kTypeAt && state[0] == 0x2c && state[7] == 0xff && state[8] == 0xff)
                changed = edit(state.first(state[1] + state[2] * 256u));
            if (changed) {
                std::memcpy(&sequence, clear.data(), sizeof sequence);
                const auto sealed = datagram.sealed;
                OA_CHECK(frames.send_again(sealed, clear, datagram.sealed));
            }
        }
        const auto payload =
            game_file::datagram_payload(datagram.from, datagram.to, datagram.sealed);
        game_file::put_chunk({.kind = game_file::ChunkKind::sent, .payload = payload}, file);
    }
    OA_CHECK(changed);
    const auto scratch = oa::test::make_scratch_directory("kingdoms-recording-state");
    const auto path = scratch / "changed.tkd";
    {
        std::ofstream out(path, std::ios::binary);
        out.write(
            reinterpret_cast<const char*>(file.data()), static_cast<std::streamsize>(file.size())
        );
    }
    auto read = recording::read_file(path);
    std::filesystem::remove_all(scratch);
    return read;
}

void check_changed_states(const std::filesystem::path& log) {
    uint32_t sequence = 0;
    // An empty slot's state is its type number, zero, and an unused bit the sender leaves clear.
    const auto unused_bit = [](std::span<uint8_t> state) {
        if (state.size() != kTypeAt + 1 || state[kTypeAt] != 0)
            return false;
        state[kTypeAt] = 1u << kTypeBits;
        return true;
    };
    const auto refused = read_changed(log, "", sequence, unused_bit);
    OA_CHECK(refused.mismatches == 1);
    OA_CHECK(
        refused.problem == "Record 0x2c in frame " + std::to_string(sequence) +
                               " differs at byte offset " + std::to_string(kTypeAt) + "."
    );
    OA_CHECK(recording::play_choice(refused).stop);

    // The game sends slot zero for a carrier that has died, and plays such a state.
    const auto lost_carrier = [](std::span<uint8_t> state) {
        if (state.size() != kCarriedState)
            return false;
        for (std::size_t at = kCarrierSlotAt; at < kCarrierSlotAt + kCarrierSlotBits; ++at)
            state[at / 8] &= static_cast<uint8_t>(~(1u << (at % 8)));
        return true;
    };
    const auto carried = read_changed(log, "", sequence, lost_carrier);
    if (!carried.problem.empty())
        std::fprintf(stderr, "lost carrier: %s\n", carried.problem.c_str());
    OA_CHECK(carried.acceptable());
    OA_CHECK(carried.rewritten_type[0x2c] > 0);

    // The installed definitions are not a mod's, so its states are not judged by them.
    const auto modded = read_changed(log, "a-mod", sequence, unused_bit);
    OA_CHECK(modded.acceptable());
    OA_CHECK(modded.rewritten_type[0x2c] == 0);
    OA_CHECK(modded.owed_type[0x2c] == modded.by_type[0x2c]);
}

} // namespace

int main() {
    const auto corpus = oa::test::require_kingdoms_corpus_directory("kingdoms recording corpus");
    (void)oa::test::require_kingdoms_game_directory("recorded unit definitions");
    Totals capture;
    Totals relay;
    bool seen[recording::type_slots]{};
    bool saw_direction_zero = false;
    bool saw_direction_one = false;
    for (const auto& pin : kStreams) {
        const auto path = corpus / pin.path;
        OA_CHECK(std::filesystem::is_regular_file(path));
        check_one(path, pin, capture, relay, seen, saw_direction_zero, saw_direction_one);
    }
    OA_CHECK(saw_direction_zero && saw_direction_one);
    for (std::size_t type = 0; type < recording::type_slots; ++type) {
        if (!seen[type])
            continue;
        const auto* reason = recording::owed_reason(static_cast<uint8_t>(type));
        OA_CHECK(reason != nullptr);
        std::printf(
            "REASON %02x %s\n", static_cast<unsigned>(type), reason == nullptr ? "" : reason
        );
    }
    for (const auto type : kNewTypes) {
        OA_CHECK(relay.checked[type] > 0);
        std::printf(
            "CHECKED %02x captures %d relay %d\n", type, capture.checked[type], relay.checked[type]
        );
    }
    for (const auto* group : {&capture, &relay})
        std::printf(
            "BYTES %s shaped %zu checked %zu total %zu deltas %d\n",
            group == &capture ? "captures" : "relay",
            group->shaped_bytes,
            group->checked_bytes,
            group->bytes,
            group->deltas
        );
    OA_CHECK(capture.checked_bytes == 414649);
    OA_CHECK(relay.checked_bytes == 349828);
    OA_CHECK(capture.deltas == 20);
    OA_CHECK(relay.deltas == 3974);
    OA_CHECK(relay.checked[0x2c] == 29983);
    OA_CHECK(capture.files == 10);
    OA_CHECK(relay.files == 2);
    OA_CHECK(capture.datagrams == kCaptureDatagrams);
    OA_CHECK(capture.stored == kCaptureStored);
    OA_CHECK(capture.compressed == kCaptureCompressed);
    OA_CHECK(capture.identical == kCaptureIdentical);
    OA_CHECK(capture.clear_tails == kCaptureClearTail);
    OA_CHECK(capture.records == kCaptureRecords);
    OA_CHECK(relay.datagrams == kRelayDatagrams);
    OA_CHECK(relay.stored == kRelayStored);
    OA_CHECK(relay.compressed == kRelayCompressed);
    OA_CHECK(relay.identical == kRelayIdentical);
    OA_CHECK(relay.clear_tails == kRelayClearTail);
    OA_CHECK(relay.records == kRelayRecords);
    const auto log = std::ranges::find_if(kStreams, &Pin::relay);
    check_damaged(corpus / log->path, corpus / kStreams[0].path);
    check_changed_states(corpus / log->path);
    return oa::test::check_exit_status();
}
