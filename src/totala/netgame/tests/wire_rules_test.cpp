// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The wire forms a mod profile's network rules add: the version rule, the
// private chat channel, the recorder's records, messages and commands, the
// frame split with recorder records, and the commander start sync record.
// The byte vectors are records two machines of such a game sent each other.

#include "oa/netgame/frame.hpp"
#include "oa/netgame/private_channel.hpp"
#include "oa/netgame/recorder_messages.hpp"
#include "oa/netgame/recorder_session.hpp"
#include "oa/netgame/unit_state.hpp"
#include "oa/netgame/wire_rules.hpp"
#include "oa/test/check.hpp"

#include <cstdio>
#include <cstring>
#include <memory>
#include <string_view>
#include <vector>

using namespace oa::netgame;
using Bytes = std::vector<uint8_t>;

namespace {

void start_case(const char* name) {
    std::printf("wire rules: %s\n", name);
    std::fflush(stdout);
}

// A whole 65-byte private record: the given head, then zeros.
Bytes private_record(std::initializer_list<uint8_t> head) {
    Bytes out(head);
    out.resize(private_record_bytes, 0);
    return out;
}

// 3.1c compares a game's major as at least the local one; a game whose
// version is not 3.1 needs the same major.
void version_rules() {
    start_case("version_rules");
    WireRules base{};
    OA_CHECK(version_admits(base, 3));
    OA_CHECK(version_admits(base, 10));
    OA_CHECK(!version_admits(base, 2));
    WireRules equal{};
    equal.version_major = 10;
    equal.version_minor = 2;
    equal.version_rule = VersionRule::equal;
    OA_CHECK(version_admits(equal, 10));
    OA_CHECK(!version_admits(equal, 3));
    OA_CHECK(!version_admits(equal, 11));
    OA_CHECK(WireRules{} == base);
}

// A challenge one machine sent another at tick 180: sub-id 0x2b, the
// length word 0x41, op 1 and 32 random bytes.
void captured_challenge_decodes() {
    start_case("captured_challenge_decodes");
    const auto record = private_record({0x05, 0x00, 0x2b, 0x41, 0x00, 0x01, 0xb3, 0xe9, 0x24, 0x5a,
                                        0x1d, 0xb0, 0x73, 0x6c, 0x2a, 0x3d, 0xff, 0xa8, 0x7c, 0xae,
                                        0x04, 0x13, 0x80, 0xce, 0x7a, 0xbb, 0x2e, 0x9a, 0xf0, 0x96,
                                        0x35, 0x53, 0xa3, 0xd1, 0xcc, 0x1c, 0x8a, 0x46});
    OA_CHECK(is_private_chat(record.data(), record.size()));
    PrivateMessage message{};
    OA_CHECK(decode_private_message(record.data(), record.size(), &message) == WireError::ok);
    OA_CHECK(message.sub_id == private_sub_integrity && message.op == integrity_op_challenge);
    OA_CHECK(message.payload[0] == 0xb3 && message.payload[31] == 0x46 && message.payload[32] == 0);
    OA_CHECK(private_message_accepted(PrivateChannel::sub_id_dispatch, message));
    OA_CHECK(private_message_accepted(PrivateChannel::integrity_only, message));
    OA_CHECK(!private_message_accepted(PrivateChannel::none, message));
    uint8_t again[private_record_bytes];
    std::size_t written = 0;
    OA_CHECK(encode_private_message(message, again, sizeof again, &written) == WireError::ok);
    OA_CHECK(written == record.size() && std::memcmp(again, record.data(), written) == 0);
}

// A timeout vote one machine proposed on a silent player: op 1, the
// target's id, flag 6.
void captured_vote_decodes() {
    start_case("captured_vote_decodes");
    const auto record =
        private_record({0x05, 0x00, 0x2c, 0x41, 0x00, 0x01, 0x18, 0x23, 0x47, 0x00, 0x06});
    PrivateMessage message{};
    OA_CHECK(decode_private_message(record.data(), record.size(), &message) == WireError::ok);
    OA_CHECK(message.sub_id == private_sub_vote && message.op == vote_op_propose);
    OA_CHECK(
        load_u32(message.payload + vote_target_offset) == 4662040u
    ); // the silent player's transport id
    OA_CHECK(message.payload[vote_flag_offset] == vote_flag_timeout);
    OA_CHECK(private_message_accepted(PrivateChannel::sub_id_dispatch, message));
    // The integrity-only form takes integrity messages alone.
    OA_CHECK(!private_message_accepted(PrivateChannel::integrity_only, message));
}

// Malformed private records are refused with what is wrong.
void malformed_private_records() {
    start_case("malformed_private_records");
    PrivateMessage message{};
    auto record = private_record({0x05, 0x00, 0x2b, 0x41, 0x00, 0x01});
    OA_CHECK(decode_private_message(record.data(), 40, &message) == WireError::truncated);
    record[3] = 0x40;
    OA_CHECK(
        decode_private_message(record.data(), record.size(), &message) == WireError::length_mismatch
    );
    const auto plain = private_record({0x05, 'h', 'i'});
    OA_CHECK(!is_private_chat(plain.data(), plain.size()));
    OA_CHECK(
        decode_private_message(plain.data(), plain.size(), &message) == WireError::bad_argument
    );
    // The integrity-only form drops an op outside 1..7, 0x20, 0x21.
    PrivateMessage odd{};
    odd.sub_id = private_sub_integrity;
    odd.op = 0x08;
    OA_CHECK(!private_message_accepted(PrivateChannel::integrity_only, odd));
    odd.op = integrity_op_data_reply;
    OA_CHECK(private_message_accepted(PrivateChannel::integrity_only, odd));
    uint8_t small[10];
    std::size_t written = 0;
    OA_CHECK(
        encode_private_message(odd, small, sizeof small, &written) == WireError::buffer_too_small
    );
}

// The recorder's record lengths: 0xfb by its length byte, the others fixed
// or by their word.
void recorder_record_lengths() {
    start_case("recorder_record_lengths");
    uint16_t length = 0;
    const uint8_t warp_done[] = {0xfb, 0x00, 0x01};
    OA_CHECK(recorder_record_length(warp_done, sizeof warp_done, &length) == WireError::ok);
    OA_CHECK(length == 3);
    const uint8_t options[] = {0xfb, 0x06, 0x04, 0x00, 0x00, 0x00, 0x00, 0x01, 0x14};
    OA_CHECK(recorder_record_length(options, sizeof options, &length) == WireError::ok);
    OA_CHECK(length == 9);
    const uint8_t camera[] = {0xfc, 0x00, 0x01, 0xd0, 0x00};
    OA_CHECK(recorder_record_length(camera, sizeof camera, &length) == WireError::ok);
    OA_CHECK(length == 5);
    const uint8_t chat[] = {0xf9};
    OA_CHECK(recorder_record_length(chat, 1, &length) == WireError::ok && length == 0x49);
    const uint8_t replayer[] = {0xfa};
    OA_CHECK(recorder_record_length(replayer, 1, &length) == WireError::ok && length == 1);
    const uint8_t state[] = {0xfd, 0x10, 0x00};
    OA_CHECK(recorder_record_length(state, sizeof state, &length) == WireError::ok);
    OA_CHECK(length == 0x0c);
    const uint8_t short_state[] = {0xfd, 0x03, 0x00};
    OA_CHECK(
        recorder_record_length(short_state, sizeof short_state, &length) ==
        WireError::zero_length_record
    );
    OA_CHECK(recorder_record_length(warp_done, 1, &length) == WireError::truncated);
    const uint8_t game[] = {0x2c};
    OA_CHECK(recorder_record_length(game, 1, &length) == WireError::invalid_type);
    // A key exchange message is stepped over by the length after its type.
    const uint8_t hello[] = {0xf7, 0x30, 0x00, 0x01};
    OA_CHECK(
        recorder_record_length(hello, sizeof hello, &length) == WireError::ok && length == 0x30
    );
    OA_CHECK(recorder_record_length(hello, 2, &length) == WireError::truncated);
    const uint8_t empty[] = {0xf7, 0x03, 0x00, 0x01};
    OA_CHECK(recorder_record_length(empty, sizeof empty, &length) == WireError::zero_length_record);
    OA_CHECK(is_recorder_record_type(0xf6) && is_recorder_record_type(0xf7));
    OA_CHECK(!is_recorder_record_type(0xf8));
}

// A remote health message, every field at its place in the 65 bytes, and the
// records it refuses.
void remote_health_record() {
    start_case("remote_health_record");
    const Bytes record = private_record({
        0x05, 0x00, 0x41, 0x41, 0x0d, 0x02, 0x04, 0x03, 0x02, 0x01,       // header, 2 units, tick
        0xe9, 0x03, 0x36, 0x00, 0xec, 0xff, 0xb8, 0x0b, 0x00, 0x80, 0x00, // unit 1001, type 54
        0xea, 0x03, 0x37, 0x00, 0x14, 0x00, 0x64, 0x00, 0x00, 0x00, 0x01  // unit 1002, finished
    });
    OA_CHECK(is_remote_health(record.data(), record.size()));
    RemoteHealthMessage message{};
    OA_CHECK(decode_remote_health(record.data(), record.size(), &message) == WireError::ok);
    OA_CHECK(message.tick == 0x01020304 && message.count == 2);
    OA_CHECK(message.records[0].unit_index == 1001 && message.records[0].type_index == 54);
    OA_CHECK(message.records[0].change == -20 && message.records[0].health == 3000);
    OA_CHECK(message.records[0].build_remaining == 0x8000 && !message.records[0].finished);
    OA_CHECK(message.records[1].change == 20 && message.records[1].finished);
    Bytes again(private_record_bytes, 0xcc);
    encode_remote_health(message, again.data());
    OA_CHECK(again == record);
    OA_CHECK(build_word(0.5F) == 0x8000 && build_word(1.0F) == 0xffff && build_word(0.0F) == 0);

    OA_CHECK(decode_remote_health(record.data(), 64, &message) == WireError::truncated);
    const auto refused = [&](std::size_t at, uint8_t value) {
        Bytes bad = record;
        bad[at] = value;
        return decode_remote_health(bad.data(), bad.size(), &message) == WireError::bad_argument;
    };
    OA_CHECK(refused(3, 64)); // another length
    OA_CHECK(refused(4, 12)); // another version
    OA_CHECK(refused(5, 0));  // no unit
    OA_CHECK(refused(5, 6));  // more units than fit
}

// A commander state, every field at its place in the 65 bytes, and the
// records it refuses.
void commander_state_record() {
    start_case("commander_state_record");
    const Bytes record = private_record({
        0x05, 0x00, 0x43, 0x41, 0x01, 0x02,       // chat, NUL, sub-id, tag, version, player slot
        0xe9, 0x03, 0x36, 0x00, 0xb8, 0x0b,       // unit 1001, type 54, health 3000
        0x00, 0x00, 0x00, 0x3f, 0x05, 0x01, 0x03, // build 0.5, state flags, ground, warped + speed
        0x00, 0x00, 0x80, 0x84, 0x03, 0x00, 0x00, 0x20, 0x00, 0x00, 0x40, 0xbc, 0x02, // x, y, z
        0xff, 0xff, 0x00, 0x40, 0x02, 0x00,            // bank -1, heading, pitch
        0x78, 0x56, 0x34, 0x12, 0x07, 0x00, 0x00, 0x00 // speed word, tick 7
    });
    OA_CHECK(record.size() == private_record_bytes);
    OA_CHECK(is_commander_state(record.data(), record.size()));
    CommanderState state{};
    OA_CHECK(decode_commander_state(record.data(), record.size(), &state) == WireError::ok);
    OA_CHECK(state.player_slot == 2 && state.unit_index == 1001 && state.type_index == 54);
    OA_CHECK(state.health == 3000 && state.build_remaining == 0.5F && state.state_flags == 5);
    OA_CHECK(state.occupancy == 1 && state.warped && state.has_speed);
    OA_CHECK(state.position[0] == ((900 << 16) | 0x8000) && state.position[1] == 32 << 16);
    OA_CHECK(state.position[2] == ((700 << 16) | 0x4000));
    OA_CHECK(state.bank == -1 && state.heading == 0x4000 && state.pitch == 2);
    OA_CHECK(state.speed == 0x12345678 && state.tick == 7);
    Bytes again(private_record_bytes, 0xcc);
    encode_commander_state(state, again.data());
    OA_CHECK(again == record);

    OA_CHECK(decode_commander_state(record.data(), 64, &state) == WireError::truncated);
    const auto refused = [&](std::size_t at, uint8_t value) {
        Bytes bad = record;
        bad[at] = value;
        return decode_commander_state(bad.data(), bad.size(), &state) == WireError::bad_argument;
    };
    OA_CHECK(refused(4, 2));     // another version
    OA_CHECK(refused(5, 10));    // no such player
    OA_CHECK(refused(8, 0));     // no type
    OA_CHECK(refused(15, 0x7f)); // a build fraction past 1
    OA_CHECK(refused(45, 0x80)); // a tick below 0
    // The other private messages are not one, and it is not one of them.
    OA_CHECK(!is_commander_state(private_record({0x05, 0x00, 0x2b, 0x41, 0x00, 0x01}).data(), 65));
    PrivateMessage message{};
    OA_CHECK(
        decode_private_message(record.data(), record.size(), &message) == WireError::length_mismatch
    );
}

// A unit identity digest: its bytes, and the fold over units (3, 7) and (4, 9)
// worked out by hand from FNV-1a over 07 00 03 00 09 00 04 00.
void identity_digest_record() {
    start_case("identity_digest_record");
    const Bytes record = private_record({
        0x05,
        0x00,
        0x31,
        0x41,
        0x01,
        0x02, // chat, NUL, sub-id, tag, version, slot
        0x02,
        0x00,
        0x78,
        0x56,
        0x34,
        0x12,
        0x96,
        0x00 // 2 units, the digest, tick 150
    });
    OA_CHECK(is_identity_digest(record.data(), record.size()));
    OA_CHECK(!is_commander_state(record.data(), record.size()));
    IdentityDigest digest{};
    OA_CHECK(decode_identity_digest(record.data(), record.size(), &digest) == WireError::ok);
    OA_CHECK(digest == (IdentityDigest{2, 2, 0x12345678u, 150}));
    Bytes again(private_record_bytes, 0xcc);
    encode_identity_digest(digest, again.data());
    OA_CHECK(again == record);
    OA_CHECK(decode_identity_digest(record.data(), 64, &digest) == WireError::truncated);
    for (const auto& [at, value] : {std::pair{4, 2}, std::pair{5, 10}}) { // version, player slot
        Bytes bad = record;
        bad[static_cast<std::size_t>(at)] = static_cast<uint8_t>(value);
        OA_CHECK(
            decode_identity_digest(bad.data(), bad.size(), &digest) == WireError::bad_argument
        );
    }
    const uint32_t fold =
        identity_digest_fold(identity_digest_fold(identity_digest_empty, 3, 7), 4, 9);
    OA_CHECK(fold == 0x4de30e14u);
}

// The host's options a recorder sent a joiner before any lock was set, and
// a warp-done message, both as their records carry them.
void captured_recorder_messages() {
    start_case("captured_recorder_messages");
    const uint8_t options_record[] = {0xfb, 0x06, 0x04, 0x00, 0x00, 0x00, 0x00, 0x01, 0x14};
    RecorderMessage message{};
    OA_CHECK(
        decode_recorder_message(options_record, sizeof options_record, &message) == WireError::ok
    );
    OA_CHECK(message.kind == RecorderMessageKind::host_options && message.size == 6);
    RecorderHostOptions options{};
    OA_CHECK(
        decode_recorder_host_options(message.payload, message.size, &options) == WireError::ok
    );
    OA_CHECK(options.autopause == 0 && options.commander_warp == 0 && options.speed_lock == 0);
    OA_CHECK(options.speed_high == 1 && options.speed_low == 20);
    uint8_t payload[recorder_host_options_bytes];
    encode_recorder_host_options(RecorderHostOptions{}, payload);
    uint8_t record[recorder_message_header_bytes + sizeof payload];
    std::size_t written = 0;
    OA_CHECK(
        encode_recorder_message(
            RecorderMessageKind::host_options,
            payload,
            sizeof payload,
            record,
            sizeof record,
            &written
        ) == WireError::ok
    );
    OA_CHECK(written == sizeof options_record);
    OA_CHECK(std::memcmp(record, options_record, written) == 0);

    uint8_t warp[3];
    OA_CHECK(
        encode_recorder_message(
            RecorderMessageKind::warp_done, nullptr, 0, warp, sizeof warp, &written
        ) == WireError::ok
    );
    OA_CHECK(written == 3 && warp[0] == 0xfb && warp[1] == 0x00 && warp[2] == 0x01);
    const uint8_t longer[] = {0xfb, 0x00, 0x01, 0x00};
    OA_CHECK(
        decode_recorder_message(longer, sizeof longer, &message) == WireError::length_mismatch
    );
    OA_CHECK(decode_recorder_message(options_record, 2, &message) == WireError::truncated);

    uint8_t camera[recorder_camera_bytes];
    encode_recorder_camera(0x0100, 0x00d0, camera);
    const uint8_t captured_camera[] = {0xfc, 0x00, 0x01, 0xd0, 0x00};
    OA_CHECK(std::memcmp(camera, captured_camera, sizeof camera) == 0);
}

// The host's chat commands change what the session holds.
void recorder_host_commands_apply() {
    start_case("recorder_host_commands_apply");
    RecorderSession session{};
    uint8_t low = 0;
    uint8_t high = 0;
    recorder_speed_range(session, 0, 20, &low, &high);
    OA_CHECK(low == 0 && high == 20);
    recorder_speed_range(session, 1, 20, &low, &high);
    OA_CHECK(low == 1 && high == 20);
    OA_CHECK(recorder_apply_host_command(session, parse_recorder_command(".syncon 0 5")));
    recorder_speed_range(session, 0, 20, &low, &high);
    OA_CHECK(low == 10 && high == 15);
    // The rules' range narrows the lock further.
    recorder_speed_range(session, 12, 18, &low, &high);
    OA_CHECK(low == 12 && high == 15);
    recorder_speed_range(session, 0, 8, &low, &high);
    OA_CHECK(low == 8 && high == 8);
    OA_CHECK(session.options.speed_lock == 1 && session.options.speed_low == 0);
    OA_CHECK(session.options.speed_high == 5);
    OA_CHECK(recorder_apply_host_command(session, parse_recorder_command(".syncon -5 20")));
    recorder_speed_range(session, 0, 20, &low, &high);
    OA_CHECK(low == 5 && high == 20);
    OA_CHECK(!recorder_apply_host_command(session, parse_recorder_command(".syncon -5 20")));
    OA_CHECK(recorder_apply_host_command(session, parse_recorder_command(".syncoff")));
    recorder_speed_range(session, 0, 20, &low, &high);
    OA_CHECK(low == 0 && high == 20);
    OA_CHECK(!recorder_apply_host_command(session, parse_recorder_command(".report")));
    // .cmdwarp turns the warp on, and the next one off.
    OA_CHECK(recorder_apply_host_command(session, parse_recorder_command(".cmdwarp")));
    OA_CHECK(session.options.commander_warp == 1);
    OA_CHECK(recorder_apply_host_command(session, parse_recorder_command(".cmdwarp")));
    OA_CHECK(session.options.commander_warp == 0);
}

// A base file: comments and blank lines skipped, the count first, then one
// building a line, "entry type x z health;", numbers signed or '$' hex.
// Reading stops at the first line in error, keeping what came before.
void recorder_base_files_read() {
    start_case("recorder_base_files_read");
    auto base = std::make_unique<RecorderBase>();
    OA_CHECK(
        recorder_read_base("; buildings\r\n\r\n15\r\n1 132 -100 140 2500;\r\n", *base) ==
        RecorderBaseRead::read
    );
    OA_CHECK(base->per_side == 15);
    OA_CHECK(base->entries[1].unit_type == 132 && base->entries[1].offset_x == -100);
    OA_CHECK(base->entries[1].offset_z == 140 && base->entries[1].health == 2500);
    OA_CHECK(
        recorder_read_base("2\n1000 $1F +5 -32768 65535; trailing\n", *base) ==
        RecorderBaseRead::read
    );
    OA_CHECK(base->per_side == 2 && base->entries[1000].unit_type == 31);
    OA_CHECK(base->entries[1000].offset_x == 5 && base->entries[1000].offset_z == -32768);
    OA_CHECK(base->entries[1000].health == 65535 && base->entries[1].unit_type == 132);
    OA_CHECK(recorder_read_base("fifteen\n", *base) == RecorderBaseRead::bad_count);
    OA_CHECK(recorder_read_base("15 \n", *base) == RecorderBaseRead::bad_count);
    OA_CHECK(recorder_read_base("2\n1001 1 0 0 1;\n", *base) == RecorderBaseRead::bad_entry);
    OA_CHECK(recorder_read_base("2\n1  1 0 0 1;\n", *base) == RecorderBaseRead::bad_type);
    OA_CHECK(recorder_read_base("2\n1 70000 0 0 1;\n", *base) == RecorderBaseRead::bad_type);
    OA_CHECK(recorder_read_base("2\n1 1 x 0 1;\n", *base) == RecorderBaseRead::bad_offset_x);
    OA_CHECK(recorder_read_base("2\n1 1 0 40000 1;\n", *base) == RecorderBaseRead::bad_offset_z);
    OA_CHECK(recorder_read_base("2\n1 1 0 0 1\n", *base) == RecorderBaseRead::bad_health);
    OA_CHECK(recorder_read_base("2\n1 1 0 0 -1;\n", *base) == RecorderBaseRead::bad_health);
    // A line in error keeps what the lines before it read.
    // The third number needs the space after it.
    OA_CHECK(recorder_read_base("3\n2 7 1 1 1;\n3 8 1\n", *base) == RecorderBaseRead::bad_offset_x);
    OA_CHECK(base->per_side == 3 && base->entries[2].unit_type == 7);
    OA_CHECK(
        recorder_base_read_text(RecorderBaseRead::bad_count) ==
        std::string_view("Erroneous number of possible buildings")
    );
    OA_CHECK(
        recorder_base_read_text(RecorderBaseRead::bad_health) ==
        std::string_view("Erroneous base file5")
    );
    OA_CHECK(recorder_base_read_text(RecorderBaseRead::read)[0] == '\0');

    auto standard = std::make_unique<RecorderBase>();
    recorder_standard_base(*standard);
    OA_CHECK(standard->per_side == 15);
    OA_CHECK(standard->entries[1].unit_type == 132 && standard->entries[15].unit_type == 52);
    OA_CHECK(standard->entries[16].unit_type == 274 && standard->entries[30].unit_type == 184);
    OA_CHECK(standard->entries[3].offset_z == 40 && standard->entries[18].offset_z == 60);
    OA_CHECK(standard->entries[30].offset_x == 190 && standard->entries[30].offset_z == -160);
    OA_CHECK(standard->entries[30].health == 1700 && standard->entries[31].unit_type == 0);
}

// A frame whose last record is a recorder's camera: 3.1c's split stops at
// it; a recorder's split takes it as a record of its own. A frame of the
// recorder's own message alone gives 3.1c nothing.
void frames_split_recorder_records() {
    start_case("frames_split_recorder_records");
    const Bytes frame{0xff, 0xff, 0xff, 0xff, 0x06, 0xfc, 0x00, 0x01, 0xd0, 0x00};
    auto records = std::make_unique<PeerRecords>();
    UnpackOutcome outcome{};
    OA_CHECK(
        unpack_frame_records(records.get(), frame.data(), frame.size(), 5, 1, 0, false, &outcome) ==
        WireError::ok
    );
    OA_CHECK(records->count == 1);
    peer_records_reset(records.get());
    records->recorder_records = true;
    OA_CHECK(
        unpack_frame_records(records.get(), frame.data(), frame.size(), 5, 1, 0, false, &outcome) ==
        WireError::ok
    );
    OA_CHECK(records->count == 2);
    const uint8_t* data = nullptr;
    uint16_t length = 0;
    OA_CHECK(pop_due_record(records.get(), 5, &data, &length) && length == 1);
    OA_CHECK(pop_due_record(records.get(), 5, &data, &length) && length == 5 && data[0] == 0xfc);

    const Bytes alone{0xff, 0xff, 0xff, 0xff, 0xfb, 0x00, 0x01};
    peer_records_reset(records.get());
    records->recorder_records = false;
    OA_CHECK(
        unpack_frame_records(records.get(), alone.data(), alone.size(), 5, 1, 0, false, &outcome) ==
        WireError::ok
    );
    OA_CHECK(records->count == 0);
    peer_records_reset(records.get());
    records->recorder_records = true;
    OA_CHECK(
        unpack_frame_records(records.get(), alone.data(), alone.size(), 5, 1, 0, false, &outcome) ==
        WireError::ok
    );
    OA_CHECK(records->count == 1);
    // A recorder record whose length cannot be read ends the split quietly.
    const Bytes cut{0xff, 0xff, 0xff, 0xff, 0x06, 0xfd, 0x02, 0x00};
    peer_records_reset(records.get());
    OA_CHECK(
        unpack_frame_records(records.get(), cut.data(), cut.size(), 5, 1, 0, false, &outcome) ==
        WireError::ok
    );
    OA_CHECK(records->count == 1);
}

// The start sync records two machines sent at tick 90 for their
// commanders (type 54 of a unit table 10 bits wide), byte for byte.
void captured_start_positions() {
    start_case("captured_start_positions");

    struct Case {
        StartPosition position;
        Bytes bytes;
    };

    const Case cases[] = {
        {{54, 9072, 992, 9072, 992},
         {0x2c, 0x15, 0x00, 0x5a, 0x00, 0x00, 0x00, 0x00, 0x00, 0x36, 0x10,
          0x6e, 0x04, 0x7c, 0x00, 0x6e, 0x04, 0x7c, 0xe0, 0xff, 0x1f}},
        {{54, 14352, 18176, 14352, 18176},
         {0x2c, 0x15, 0x00, 0x5a, 0x00, 0x00, 0x00, 0x00, 0x00, 0x36, 0x10,
          0x02, 0x07, 0xe0, 0x08, 0x02, 0x07, 0xe0, 0xe8, 0xff, 0x1f}},
    };
    constexpr unsigned def_bits = 10;
    for (const auto& c : cases) {
        uint8_t storage[unit_state_writer_words * bit_stream_word_bytes];
        BitWriter writer;
        bit_writer_init(&writer, storage, unit_state_writer_words);
        uint16_t length = 0;
        OA_CHECK(
            unit_state_write_start_position(&writer, 90, c.position, def_bits, &length) ==
            WireError::ok
        );
        OA_CHECK(length == c.bytes.size());
        OA_CHECK(std::memcmp(storage, c.bytes.data(), c.bytes.size()) == 0);
        int16_t x = 0;
        int16_t z = 0;
        OA_CHECK(unit_state_start_position(c.bytes.data(), c.bytes.size(), def_bits, &x, &z));
        OA_CHECK(x == c.position.x && z == c.position.z);
    }
    // An ordinary record with an empty list gives no position, nor does one
    // for another unit index or with fewer than two points.
    const Bytes empty{0x2c, 0x0b, 0x00, 0x5a, 0x00, 0x00, 0x00, 0xff, 0xff, 0x01, 0x00};
    int16_t x = 0;
    int16_t z = 0;
    OA_CHECK(!unit_state_start_position(empty.data(), empty.size(), def_bits, &x, &z));
    auto other = cases[0].bytes;
    other[7] = 0x01;
    OA_CHECK(!unit_state_start_position(other.data(), other.size(), def_bits, &x, &z));
    auto one_point = cases[0].bytes;
    one_point[10] = static_cast<uint8_t>(one_point[10] & ~0x10); // count 2 becomes 0
    OA_CHECK(!unit_state_start_position(one_point.data(), one_point.size(), def_bits, &x, &z));
    OA_CHECK(!unit_state_start_position(cases[0].bytes.data(), 12, def_bits, &x, &z));
}

} // namespace

int main() {
    version_rules();
    captured_challenge_decodes();
    captured_vote_decodes();
    malformed_private_records();
    recorder_record_lengths();
    commander_state_record();
    identity_digest_record();
    remote_health_record();
    captured_recorder_messages();
    recorder_host_commands_apply();
    recorder_base_files_read();
    frames_split_recorder_records();
    captured_start_positions();
    return oa::test::check_exit_status();
}
