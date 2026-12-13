// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The shared session and frame layer taken with a record layout and a player
// table that are not 3.1c's: different lengths, a different self-sized type,
// and a player id at a different stride and offset.

#include "oa/netgame/transport/frame.hpp"
#include "oa/netgame/transport/session.hpp"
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

} // namespace

int main() {
    made_up_records_split();
    spread_base_is_optional();
    player_table_stride();
    session_takes_made_up_rules();
    if (failures != 0) {
        std::fprintf(stderr, "%d checks failed\n", failures);
        return 1;
    }
    std::printf("record shape: ok\n");
    return 0;
}
