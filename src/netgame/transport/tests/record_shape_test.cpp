// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The shared session and frame layer taken with a record layout and a player
// table that are not 3.1c's: different lengths, a different self-sized type,
// and a player id at a different stride and offset.

#include "oa/netgame/transport/condenser.hpp"
#include "oa/netgame/transport/frame.hpp"
#include "oa/netgame/transport/session.hpp"
#include "oa/netgame/transport/wire.hpp"
#include "oa/netgame/transport/wire_rules.hpp"

#include <cstdio>
#include <cstring>
#include <memory>
#include <vector>

using namespace oa::netgame;

namespace {

int failures = 0;
const char* current_test = "";

#define CHECK(condition)                                                                           \
    do {                                                                                           \
        if (!(condition)) {                                                                        \
            ++failures;                                                                            \
            std::fprintf(stderr, "%s: %s:%d: %s\n", current_test, __FILE__, __LINE__, #condition); \
        }                                                                                          \
    } while (0)

void start_case(const char* name) {
    current_test = name;
    std::printf("record shape: %s\n", name);
    std::fflush(stdout);
}

// Types 0x10..0x14. 0x10 is 4 bytes, 0x14 carries its length. 3.1c's 0x10 is
// 22 bytes and only 0x2c is self-sized.
RecordLayout made_up_layout() {
    RecordLayout layout{};
    layout.first_type = 0x10;
    layout.last_type = 0x14;
    layout.self_sized_first = 0x14;
    layout.self_sized_last = 0x14;
    layout.length[0x10] = 4;
    layout.length[0x11] = 8;
    layout.phase[0x10] = 0x3c;
    return layout;
}

std::vector<uint8_t> frame_bytes(std::initializer_list<uint8_t> records) {
    std::vector<uint8_t> frame(frame_header_bytes, 0);
    frame.insert(frame.end(), records.begin(), records.end());
    return frame;
}

void made_up_records_split() {
    start_case("made_up_records_split");
    const auto layout = made_up_layout();
    CHECK(layout_table_length(nullptr, 0x10) == 22);
    CHECK(layout_table_length(&layout, 0x10) == 4);
    CHECK(layout_self_sized(&layout, 0x14));
    CHECK(!layout_self_sized(nullptr, 0x14));
    CHECK(!layout_has_type(&layout, 0x02));
    CHECK(layout_has_type(nullptr, 0x02));

    const auto shaped = frame_bytes({0x10, 0x01, 0x02, 0x03, 0x14, 0x06, 0x00, 0xaa, 0xbb, 0xcc});
    auto records = std::make_unique<PeerRecords>();
    records->record_layout = &layout;
    UnpackOutcome outcome{};
    CHECK(
        unpack_frame_records(
            records.get(), shaped.data(), shaped.size(), 10, 1, 2, false, &outcome
        ) == WireError::ok
    );
    CHECK(outcome == UnpackOutcome::unpacked);
    const uint8_t* data = nullptr;
    uint16_t length = 0;
    CHECK(pop_due_record(records.get(), 10, &data, &length) && length == 4 && data[0] == 0x10);
    CHECK(pop_due_record(records.get(), 10, &data, &length) && length == 6 && data[0] == 0x14);
    CHECK(!pop_due_record(records.get(), 10, &data, &length));

    const auto rejected = frame_bytes({0x02, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0});
    auto other = std::make_unique<PeerRecords>();
    other->record_layout = &layout;
    CHECK(
        unpack_frame_records(
            other.get(), rejected.data(), rejected.size(), 10, 1, 2, false, &outcome
        ) == WireError::ok
    );
    CHECK(!pop_due_record(other.get(), 10, &data, &length));

    auto plain = std::make_unique<PeerRecords>();
    CHECK(
        unpack_frame_records(
            plain.get(), rejected.data(), rejected.size(), 10, 1, 2, false, &outcome
        ) == WireError::ok
    );
    CHECK(pop_due_record(plain.get(), 10, &data, &length) && length == 13 && data[0] == 0x02);
}

void spread_base_is_optional() {
    start_case("spread_base_is_optional");
    const auto layout = made_up_layout();
    const auto shaped = frame_bytes({0x10, 0x01, 0x02, 0x03});
    auto quiet = std::make_unique<PeerRecords>();
    quiet->record_layout = &layout;
    UnpackOutcome outcome{};
    CHECK(
        unpack_frame_records(quiet.get(), shaped.data(), shaped.size(), 40, 1, 2, true, &outcome) ==
        WireError::ok
    );
    CHECK(quiet->spread_base == 0);

    auto remembered = std::make_unique<PeerRecords>();
    remembered->record_layout = &layout;
    remembered->remember_spread_base = true;
    CHECK(
        unpack_frame_records(
            remembered.get(), shaped.data(), shaped.size(), 40, 1, 2, true, &outcome
        ) == WireError::ok
    );
    CHECK(remembered->spread_base == 40 && outcome == UnpackOutcome::unpacked);
    CHECK(
        unpack_frame_records(
            remembered.get(), shaped.data(), shaped.size(), 77, 1, 2, true, &outcome
        ) == WireError::ok
    );
    CHECK(outcome == UnpackOutcome::requeued && remembered->spread_base == 40);

    auto empty = std::make_unique<PeerRecords>();
    empty->remember_spread_base = true;
    CHECK(
        unpack_frame_records(empty.get(), nullptr, 0, 15, 1, 2, false, &outcome) == WireError::ok
    );
    CHECK(empty->spread_base == 15);
}

void player_table_stride() {
    start_case("player_table_stride");
    constexpr std::size_t stride = 20;
    constexpr std::size_t id_offset = 7;
    uint8_t seats[3 * stride]{};
    const auto set_id = [&](std::size_t index, uint32_t id) {
        store_u32(seats + index * stride + id_offset, id);
    };
    set_id(0, 10);
    set_id(1, 20);
    set_id(2, 30);

    const auto fill = [](FrameReceiver* receiver) {
        uint8_t frame[5]{};
        store_u32(frame, static_cast<uint32_t>(unicast_frame_sequence));
        frame[4] = 0x00;
        FrameDeliveries out{};
        for (uint32_t id = 10; id <= 100; id += 10)
            CHECK(
                frame_receiver_accept(receiver, id, 0, frame, sizeof frame, &out) == WireError::ok
            );
    };

    auto named = std::make_unique<FrameReceiver>();
    fill(named.get());
    named->players = PlayerIdView{seats, 3, stride, id_offset};
    FrameDeliveries out{};
    uint8_t frame[5]{};
    store_u32(frame, static_cast<uint32_t>(unicast_frame_sequence));
    CHECK(frame_receiver_accept(named.get(), 77, 0, frame, sizeof frame, &out) == WireError::ok);
    CHECK(named->peers[3].peer_id == 77);
    CHECK(named->peers[0].peer_id == 10 && named->peers[1].peer_id == 20);

    auto missed = std::make_unique<FrameReceiver>();
    fill(missed.get());
    missed->players = PlayerIdView{seats, 3, stride, 0};
    CHECK(frame_receiver_accept(missed.get(), 77, 0, frame, sizeof frame, &out) == WireError::ok);
    CHECK(missed->peers[0].peer_id == 77);

    auto receiver = std::make_unique<FrameReceiver>();
    receiver->remember_spread_base = true;
    const auto layout = made_up_layout();
    receiver->record_layout = &layout;
    auto* peer = frame_receiver_find_peer(receiver.get(), 5);
    CHECK(peer != nullptr && peer->records.remember_spread_base);
    CHECK(peer->records.record_layout == &layout);
}

void session_takes_made_up_rules() {
    start_case("session_takes_made_up_rules");
    WireRules rules{};
    for (std::size_t i = 0; i < rules.application_guid.size(); ++i)
        rules.application_guid[i] = static_cast<uint8_t>(0xa0 + i);
    rules.version_major = 9;
    rules.version_minor = 4;
    rules.join_version_word = 0x1234;
    rules.join_version_mark = 0x5678;
    rules.max_players = 6;
    rules.lobby_player_limit = 5;
    rules.seat_limit = 4;
    rules.session_flags = 0x11;
    rules.records = made_up_layout();
    session::Session session{};
    session::session_use_rules(&session, rules);
    CHECK(std::memcmp(session.application.bytes, rules.application_guid.data(), 16) == 0);
    CHECK(std::memcmp(session.desc.application_guid, rules.application_guid.data(), 16) == 0);
    CHECK(session.join_version_word == 0x1234 && session.join_version_mark == 0x5678);
    CHECK(session.max_players == 6 && session.lobby_player_limit == 5 && session.seat_limit == 4);
    CHECK(session.create_flags == 0x11);
    CHECK(rules.version_major == 9 && rules.version_minor == 4);
    CHECK(rules.records.self_sized_first == 0x14);
    const WireRules ordinary{};
    CHECK(ordinary.application_guid != rules.application_guid);
    CHECK(ordinary.join_version_word != rules.join_version_word);
    CHECK(ordinary.records.self_sized_first != rules.records.self_sized_first);
    CHECK(ordinary.seat_limit != rules.seat_limit);
}

void wire_lengths_follow_the_layout() {
    start_case("wire_lengths_follow_the_layout");
    const auto layout = made_up_layout();
    uint16_t length = 0;
    const uint8_t table_type[] = {0x10, 0x01, 0x02, 0x03};
    CHECK(record_wire_length(table_type, sizeof table_type, &length, &layout) == WireError::ok);
    CHECK(length == 4);
    CHECK(std::strcmp(wire_error_name(WireError::ok), "ok") == 0);

    const uint8_t self_sized[] = {0x14, 0x06, 0x00, 0xaa, 0xbb, 0xcc};
    CHECK(record_wire_length(self_sized, sizeof self_sized, &length, &layout) == WireError::ok);
    CHECK(length == 6);

    const uint8_t outside[] = {0x02};
    CHECK(record_wire_length(outside, sizeof outside, &length, &layout) == WireError::invalid_type);
    CHECK(std::strcmp(wire_error_name(WireError::invalid_type), "invalid record type") == 0);

    const uint8_t zero_length[] = {0x12};
    CHECK(
        record_wire_length(zero_length, sizeof zero_length, &length, &layout) ==
        WireError::zero_length_record
    );
    CHECK(length == 0);
    CHECK(std::strcmp(wire_error_name(WireError::zero_length_record), "zero-length record") == 0);
}

// 31 records of 4 bytes. (31 << 4) / 3 is 165 and (31 << 4) / 30 is 16, so
// the two spans stamp different ticks.
std::vector<uint8_t> thirty_one_records() {
    std::vector<uint8_t> frame(frame_header_bytes, 0);
    for (int index = 0; index < 31; ++index) {
        frame.push_back(0x10);
        frame.push_back(static_cast<uint8_t>(index));
        frame.push_back(0);
        frame.push_back(0);
    }
    return frame;
}

std::vector<int32_t> due_ticks(PeerRecords* records, int32_t first, int32_t last) {
    std::vector<int32_t> ticks;
    const uint8_t* data = nullptr;
    uint16_t length = 0;
    for (int32_t tick = first; tick <= last; ++tick)
        while (pop_due_record(records, tick, &data, &length))
            ticks.push_back(tick);
    return ticks;
}

void expect_ticks(const std::vector<int32_t>& got, const int32_t* expected, std::size_t count) {
    CHECK(got.size() == count);
    const auto shared = got.size() < count ? got.size() : count;
    for (std::size_t index = 0; index < shared; ++index)
        CHECK(got[index] == expected[index]);
}

void spread_base_sets_the_span() {
    start_case("spread_base_sets_the_span");
    CHECK((31 << 4) / 3 == 165);
    CHECK((31 << 4) / 30 == 16);
    const auto layout = made_up_layout();
    const auto one = frame_bytes({0x10, 0x01, 0x02, 0x03});
    const auto many = thirty_one_records();

    auto remembered = std::make_unique<PeerRecords>();
    remembered->record_layout = &layout;
    remembered->remember_spread_base = true;
    UnpackOutcome outcome{};
    CHECK(
        unpack_frame_records(remembered.get(), one.data(), one.size(), 40, 1, 2, true, &outcome) ==
        WireError::ok
    );
    CHECK(remembered->spread_base == 40);
    const uint8_t* data = nullptr;
    uint16_t length = 0;
    CHECK(pop_due_record(remembered.get(), 40, &data, &length));
    CHECK(!pop_due_record(remembered.get(), 40, &data, &length));
    CHECK(
        unpack_frame_records(
            remembered.get(), many.data(), many.size(), 43, 1, 2, true, &outcome
        ) == WireError::ok
    );
    // Step 165 over a span of 3: one record at 43, then ten at each later tick.
    const int32_t span_of_three[] = {
        43, 44, 44, 44, 44, 44, 44, 44, 44, 44, 44, 45, 45, 45, 45, 45,
        45, 45, 45, 45, 45, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46,
    };
    const auto from_base = due_ticks(remembered.get(), 43, 73);
    expect_ticks(from_base, span_of_three, 31);

    auto plain = std::make_unique<PeerRecords>();
    plain->record_layout = &layout;
    CHECK(
        unpack_frame_records(plain.get(), many.data(), many.size(), 43, 1, 2, true, &outcome) ==
        WireError::ok
    );
    CHECK(plain->spread_base == 0);
    // Step 16 over a span of 30: one record on each tick from 43 through 73.
    const int32_t span_of_thirty[] = {
        43, 44, 45, 46, 47, 48, 49, 50, 51, 52, 53, 54, 55, 56, 57, 58,
        59, 60, 61, 62, 63, 64, 65, 66, 67, 68, 69, 70, 71, 72, 73,
    };
    const auto from_zero = due_ticks(plain.get(), 43, 73);
    expect_ticks(from_zero, span_of_thirty, 31);
    CHECK(from_base != from_zero);
}

// A transport that keeps the one datagram a condenser sends.
struct SentDatagram {
    std::vector<uint8_t> bytes{};

    static uint32_t
    send(void* context, uint32_t, uint32_t, uint32_t, const uint8_t* data, uint32_t size) {
        static_cast<SentDatagram*>(context)->bytes.assign(data, data + size);
        return transport_result::ok;
    }
};

// A transport that hands one datagram back once.
struct HeldDatagram {
    const uint8_t* bytes{};
    uint32_t size{};
    bool delivered{};

    static uint32_t
    receive(void* context, uint32_t* from, uint32_t* to, uint8_t* buffer, uint32_t* size) {
        auto* held = static_cast<HeldDatagram*>(context);
        if (held->delivered)
            return transport_result::no_messages;
        *from = 1;
        *to = 2;
        std::memcpy(buffer, held->bytes, held->size);
        *size = held->size;
        held->delivered = true;
        return transport_result::ok;
    }
};

std::vector<uint8_t> send_equal_bytes(uint32_t count, bool compress) {
    auto condenser = std::make_unique<Condenser>();
    condenser_init(condenser.get());
    std::vector<uint8_t> payload(count, 0x7a);
    SentDatagram sent;
    const NetTransport transport{&sent, SentDatagram::send, nullptr};
    CHECK(condenser_stage(condenser.get(), 2, payload.data(), count));
    CHECK(
        condenser_send(condenser.get(), transport, nullptr, 1, 0, compress, 0, nullptr) ==
        transport_result::ok
    );
    return sent.bytes;
}

void stored_below_thirteen_bytes() {
    start_case("stored_below_thirteen_bytes");
    const auto twelve = send_equal_bytes(12, true);
    CHECK(twelve.size() == 15 && twelve[0] == condenser_type_stored);

    const auto thirteen = send_equal_bytes(13, true);
    CHECK(thirteen.size() < 16 && thirteen[0] == condenser_type_compressed);
    auto receiver = std::make_unique<Condenser>();
    condenser_init(receiver.get());
    HeldDatagram held{thirteen.data(), static_cast<uint32_t>(thirteen.size()), false};
    const NetTransport transport{&held, nullptr, HeldDatagram::receive};
    uint8_t decoded[32]{};
    uint32_t from = 0;
    uint32_t to = 0;
    uint32_t size = sizeof decoded;
    CHECK(
        condenser_receive(receiver.get(), transport, nullptr, &from, &to, decoded, &size) ==
        transport_result::ok
    );
    CHECK(size == 13);
    for (uint32_t index = 0; index < size; ++index)
        CHECK(decoded[index] == 0x7a);

    const auto stored = send_equal_bytes(13, false);
    CHECK(stored.size() == 16 && stored[0] == condenser_type_stored);
}

void counted_type_is_a_bound() {
    start_case("counted_type_is_a_bound");
    const auto sent = static_cast<std::size_t>(TrafficChannel::sent);
    const auto received = static_cast<std::size_t>(TrafficChannel::received);
    TrafficStats stats{};
    traffic_stats_count_record(&stats, 0x2e, 9, TrafficChannel::sent);
    CHECK(stats.record_count[0x2e][sent] == 0);
    CHECK(stats.record_bytes[0x2e][sent] == 0);
    CHECK(stats.channel_records[sent] == 1);
    CHECK(stats.channel_bytes[sent] == 9);

    traffic_stats_count_record(&stats, 0x2e, 9, TrafficChannel::received, 0x2e);
    CHECK(stats.record_count[0x2e][received] == 1);
    CHECK(stats.record_bytes[0x2e][received] == 9);
    CHECK(stats.channel_records[received] == 1);
    CHECK(stats.channel_bytes[received] == 9);

    traffic_stats_count_record(&stats, 0x2c, 4, TrafficChannel::sent);
    CHECK(stats.record_count[0x2c][sent] == 1);
    CHECK(stats.channel_records[sent] == 2);

    traffic_stats_reset(&stats, 12);
    CHECK(stats.reset_tick == 12);
    CHECK(stats.record_count[0x2e][received] == 0);
    CHECK(stats.record_count[0x2c][sent] == 0);
    CHECK(stats.channel_records[sent] == 0);
    CHECK(stats.channel_records[received] == 0);
    CHECK(stats.channel_bytes[sent] == 0);
}

} // namespace

int main() {
    made_up_records_split();
    spread_base_is_optional();
    player_table_stride();
    session_takes_made_up_rules();
    wire_lengths_follow_the_layout();
    spread_base_sets_the_span();
    stored_below_thirteen_bytes();
    counted_type_is_a_bound();
    if (failures != 0) {
        std::fprintf(stderr, "%d checks failed\n", failures);
        return 1;
    }
    std::printf("record shape: ok\n");
    return 0;
}
