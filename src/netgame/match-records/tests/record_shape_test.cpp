// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The shared seat lookups and record admission, driven by a record that is
// not a ten-seat player record: five seats, the id after the occupied word,
// and status bytes that are not 0, 1, 2 and 4.

#include "oa/netgame/match_records/admission.hpp"
#include "oa/netgame/match_records/seats.hpp"
#include "oa/netgame/match_records/shaped.hpp"
#include "oa/test/check.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <span>

namespace {

struct OddSeat {
    uint8_t status{};
    uint8_t pad[3]{};
    uint32_t in_use{};
    uint32_t player_id{};
};

struct OddAccess {
    static uint32_t id(const OddSeat& seat) noexcept { return seat.player_id; }

    static uint8_t status(const OddSeat& seat) noexcept { return seat.status; }

    static uint32_t in_use(const OddSeat& seat) noexcept { return seat.in_use; }
};

struct OddInfo {
    uint16_t before{};
    uint8_t flags{};
};

struct OddHost {
    static uint8_t mark(const OddInfo& info) noexcept { return info.flags; }
};

// Answers occupied for every seat, whatever the seat's own occupied word says.
struct EverySeatOccupied {
    static uint32_t id(const OddSeat& seat) noexcept { return seat.player_id; }

    static uint8_t status(const OddSeat& seat) noexcept { return seat.status; }

    static uint32_t in_use(const OddSeat&) noexcept { return 1; }
};

struct OddWire {
    uint32_t tail{};
    uint8_t head{};
};

constexpr uint8_t status_free = 9;
constexpr uint8_t status_local = 4;
constexpr uint8_t status_computer = 6;
constexpr uint8_t status_closed = 8;
constexpr uint32_t absent_id = 0x11111111u;
constexpr uint8_t host_mask = 0x04;

oa::netgame::match_records::SeatRules odd_rules() {
    return oa::netgame::match_records::SeatRules{
        status_free, status_local, status_computer, status_closed, absent_id
    };
}

std::array<OddSeat, 5> odd_seats() {
    std::array<OddSeat, 5> seats{};
    seats[0] = OddSeat{status_local, {}, 1u, 0xA1u};
    seats[1] = OddSeat{status_free, {}, 0u, 0xA2u};
    seats[2] = OddSeat{status_computer, {}, 1u, 0xA3u};
    seats[3] = OddSeat{1, {}, 0u, 0xA4u};
    seats[4] = OddSeat{status_closed, {}, 0u, 0xA5u};
    return seats;
}

void odd_seat_ids() {
    using namespace oa::netgame::match_records;
    const auto seats = odd_seats();
    const auto rules = odd_rules();
    const std::span<const OddSeat> view(seats);
    const auto first = seat_id<OddSeat, OddAccess>(view, 0, rules);
    const auto free = seat_id<OddSeat, OddAccess>(view, 1, rules);
    const auto computer = seat_id<OddSeat, OddAccess>(view, 2, rules);
    const auto past = seat_id<OddSeat, OddAccess>(view, 5, rules);
    OA_CHECK(first == 0xA1u);
    OA_CHECK(free == absent_id);
    OA_CHECK(computer == 0xA3u);
    OA_CHECK(past == absent_id);
    OA_CHECK(view.size() == 5);

    const auto found = seat_index_of<OddSeat, OddAccess>(view, 0xA3u, rules);
    const auto hidden = seat_index_of<OddSeat, OddAccess>(view, 0xA2u, rules);
    const auto none = seat_index_of<OddSeat, OddAccess>(view, absent_id, rules);
    OA_CHECK(found == 2);
    OA_CHECK(hidden == 5);
    OA_CHECK(none == 5);

    const auto* seat = seat_of_id<const OddSeat, OddAccess>(view, 0xA3u, rules);
    OA_CHECK(seat == &seats[2]);
    const auto* missing = seat_of_id<const OddSeat, OddAccess>(view, 0xA2u, rules);
    OA_CHECK(missing == nullptr);
}

void odd_seat_walks() {
    using namespace oa::netgame::match_records;
    auto seats = odd_seats();
    const auto rules = odd_rules();
    const std::span<const OddSeat> view(seats);
    const auto local = first_id_with_status<OddSeat, OddAccess>(view, status_local, rules);
    const auto machine = first_machine_player_id<OddSeat, OddAccess>(view, rules);
    const auto open = free_seat_index<OddSeat, OddAccess>(view, rules);
    const auto here = simulated_here<OddSeat, OddAccess>(seats[0], rules);
    const auto idle_free = simulated_here<OddSeat, OddAccess>(seats[1], rules);
    const auto computer = simulated_here<OddSeat, OddAccess>(seats[2], rules);
    OA_CHECK(local == 0xA1u);
    OA_CHECK(machine == 0xA1u);
    OA_CHECK(open == 1);
    OA_CHECK(here);
    OA_CHECK(!idle_free);
    OA_CHECK(computer);

    seats[0].in_use = 0;
    const std::span<const OddSeat> idle(seats);
    const auto still_local = first_id_with_status<OddSeat, OddAccess>(idle, status_local, rules);
    const auto next_machine = first_machine_player_id<OddSeat, OddAccess>(idle, rules);
    OA_CHECK(still_local == 0xA1u);
    OA_CHECK(next_machine == 0xA3u);

    seats[0].in_use = 1;
    seats[1].status = status_closed;
    const std::span<const OddSeat> closed_free(seats);
    const auto later = free_seat_index<OddSeat, OddAccess>(closed_free, rules);
    OA_CHECK(later == 3);

    for (auto& seat : seats)
        seat.status = status_closed;
    seats[0].status = status_free;
    seats[0].in_use = 0;
    const std::span<const OddSeat> only_first(seats);
    const auto first_open = free_seat_index<OddSeat, OddAccess>(only_first, rules);
    OA_CHECK(first_open == 0);
}

void odd_host_mark() {
    using namespace oa::netgame::match_records;
    const auto seats = odd_seats();
    const std::span<const OddSeat> view(seats);
    std::array<OddInfo, 5> info{};
    info[0].flags = host_mask;
    info[2].flags = host_mask;
    const auto host = host_seat_index<OddSeat, OddAccess, OddHost>(
        view, host_mask, [&](const OddSeat& seat) noexcept -> const OddInfo* {
            const auto index = static_cast<std::size_t>(&seat - seats.data());
            if (index == 2)
                return nullptr;
            return &info[index];
        }
    );
    OA_CHECK(host == 0);
    info[0].flags = 0x01;
    info[1].flags = host_mask;
    const auto skipped = host_seat_index<OddSeat, OddAccess, OddHost>(
        view, host_mask, [&](const OddSeat& seat) noexcept -> const OddInfo* {
            const auto index = static_cast<std::size_t>(&seat - seats.data());
            return &info[index];
        }
    );
    OA_CHECK(skipped == 2);

    info = {};
    info[1].flags = host_mask;
    const auto empty = host_seat_index<OddSeat, OddAccess, OddHost>(
        view, host_mask, [&](const OddSeat& seat) noexcept -> const OddInfo* {
            const auto index = static_cast<std::size_t>(&seat - seats.data());
            return &info[index];
        }
    );
    const auto every = host_seat_index<OddSeat, EverySeatOccupied, OddHost>(
        view, host_mask, [&](const OddSeat& seat) noexcept -> const OddInfo* {
            const auto index = static_cast<std::size_t>(&seat - seats.data());
            return &info[index];
        }
    );
    OA_CHECK(empty == 5);
    OA_CHECK(every == 1);
}

void odd_highest_id() {
    using namespace oa::netgame::match_records;
    auto seats = odd_seats();
    constexpr uint8_t mirrored = 3;
    seats[0].player_id = 0x10;
    seats[2].status = mirrored;
    seats[2].player_id = 0x80000001u;
    seats[4].status = status_closed;
    seats[4].in_use = 1;
    seats[4].player_id = 0xffffffffu;
    const std::span<const OddSeat> view(seats);
    const auto mirrored_wins =
        highest_id_seat_index<OddSeat, OddAccess>(view, status_local, mirrored);
    OA_CHECK(mirrored_wins == 2);

    seats[0].player_id = 0x80000001u;
    const std::span<const OddSeat> tied(seats);
    const auto earlier = highest_id_seat_index<OddSeat, OddAccess>(tied, status_local, mirrored);
    OA_CHECK(earlier == 0);

    seats[2].status = status_computer;
    const std::span<const OddSeat> local_only(seats);
    const auto local_wins =
        highest_id_seat_index<OddSeat, OddAccess>(local_only, status_local, mirrored);
    OA_CHECK(local_wins == 0);

    for (auto& seat : seats)
        seat.in_use = 0;
    seats[3].in_use = 1;
    seats[3].status = status_local;
    seats[3].player_id = 0;
    const std::span<const OddSeat> zero_id(seats);
    const auto zero = highest_id_seat_index<OddSeat, OddAccess>(zero_id, status_local, mirrored);
    OA_CHECK(zero == 3);

    seats[3].status = status_computer;
    const std::span<const OddSeat> none(seats);
    const auto missing = highest_id_seat_index<OddSeat, OddAccess>(none, status_local, mirrored);
    OA_CHECK(missing == 5);

    seats = odd_seats();
    seats[1].status = status_local;
    seats[1].player_id = 0xfffffff0u;
    seats[1].in_use = 0;
    const std::span<const OddSeat> gap(seats);
    const auto skipped = highest_id_seat_index<OddSeat, OddAccess>(gap, status_local, mirrored);
    const auto counted =
        highest_id_seat_index<OddSeat, EverySeatOccupied>(gap, status_local, mirrored);
    OA_CHECK(skipped == 0);
    OA_CHECK(counted == 1);
}

void made_up_phase_and_length() {
    using namespace oa::netgame;
    RecordLayout made{};
    made.first_type = 0x10;
    made.last_type = 0x12;
    made.phase[0x10] = 0x02;
    made.length[0x10] = 9;
    OA_CHECK(match_records::narrow_record_admitted(&made, 0x10, 0x02));
    OA_CHECK(!match_records::narrow_record_admitted(&made, 0x10, 0x04));
    OA_CHECK(!match_records::narrow_record_admitted(&made, 0x02, 0xff));
    OA_CHECK(match_records::narrow_record_admitted(nullptr, 0x10, 4));
    OA_CHECK(!match_records::narrow_record_admitted(nullptr, 0x10, 2));
    OA_CHECK(match_records::narrow_record_admitted(nullptr, 0x02, 1));
    OA_CHECK(!match_records::narrow_record_admitted(nullptr, 0x09, 1));
    OA_CHECK(layout_table_length(&made, 0x10) == 9);
    OA_CHECK(layout_table_length(nullptr, 0x10) == 22);
}

void shaped_record_uses_the_callers_type() {
    using namespace oa::netgame;
    match_records::FeatureEvent<0x3a> event{};
    event.action = 0xfd;
    event.x = 0x1234;
    event.y = 0x00ab;
    uint8_t bytes[8]{};
    std::size_t written = 0;
    const auto error = match_records::encode_shaped(
        event, event.type, 6, bytes, sizeof bytes, &written, [](auto& writer, auto& record) {
            match_records::visit_fields(writer, record);
        }
    );
    OA_CHECK(error == WireError::ok);
    OA_CHECK(written == 6);
    OA_CHECK(bytes[0] == 0x3a);
    OA_CHECK(bytes[1] == 0xfd);
    OA_CHECK(bytes[2] == 0x34);
    OA_CHECK(bytes[3] == 0x12);
    OA_CHECK(bytes[4] == 0xab);
    OA_CHECK(bytes[5] == 0x00);

    OddWire odd{};
    odd.tail = 0x11223344u;
    odd.head = 0x7e;
    uint8_t shaped[8]{};
    std::size_t shaped_written = 0;
    const auto shaped_error = match_records::encode_shaped(
        odd, 0x3a, 6, shaped, sizeof shaped, &shaped_written, [](auto& writer, auto& record) {
            writer.u8(record.head);
            writer.u32(record.tail);
        }
    );
    OA_CHECK(shaped_error == WireError::ok);
    OA_CHECK(shaped[0] == 0x3a);
    OA_CHECK(shaped[1] == 0x7e);
    OA_CHECK(shaped[2] == 0x44);
    OA_CHECK(shaped[3] == 0x33);
    OA_CHECK(shaped[4] == 0x22);
    OA_CHECK(shaped[5] == 0x11);

    OddWire back{};
    const auto decoded = match_records::decode_shaped(
        shaped, shaped_written, 0x3a, 6, &back, [](auto& reader, auto& record) {
            reader.u8(record.head);
            reader.u32(record.tail);
        }
    );
    OA_CHECK(decoded == WireError::ok);
    OA_CHECK(back.head == 0x7e);
    OA_CHECK(back.tail == 0x11223344u);

    back.head = 0x5c;
    back.tail = 0x99u;
    const auto null_out = match_records::decode_shaped(
        shaped, 6, 0x3a, 6, static_cast<OddWire*>(nullptr), [](auto& reader, auto& record) {
            reader.u8(record.head);
            reader.u32(record.tail);
        }
    );
    const auto null_bytes = match_records::decode_shaped(
        static_cast<const uint8_t*>(nullptr), 6, 0x3a, 6, &back, [](auto&, auto&) {}
    );
    OA_CHECK(null_out == WireError::bad_argument);
    OA_CHECK(null_bytes == WireError::bad_argument);
    OA_CHECK(back.head == 0x5c);
    OA_CHECK(back.tail == 0x99u);

    const auto short_size =
        match_records::decode_shaped(shaped, 5, 0x3a, 6, &back, [](auto&, auto&) {});
    const auto long_size =
        match_records::decode_shaped(shaped, 7, 0x3a, 6, &back, [](auto&, auto&) {});
    const auto wrong_type =
        match_records::decode_shaped(shaped, 6, 0x3b, 6, &back, [](auto&, auto&) {});
    const auto zero = match_records::decode_shaped(shaped, 0, 0x3a, 0, &back, [](auto&, auto&) {});
    OA_CHECK(short_size == WireError::truncated);
    OA_CHECK(long_size == WireError::length_mismatch);
    OA_CHECK(wrong_type == WireError::invalid_type);
    OA_CHECK(zero == WireError::zero_length_record);
    OA_CHECK(back.head == 0x5c);
    OA_CHECK(back.tail == 0x99u);
}

void shaped_other_bodies_keep_their_fields() {
    using namespace oa::netgame;
    using namespace oa::netgame::match_records;

    CobStart<0x41> script{};
    script.unit_index = 0x0210;
    script.function_index = -2;
    script.argument_count = 1;
    script.args[0] = 0x04030201u;
    uint8_t script_bytes[22]{};
    std::size_t script_written = 0;
    const auto script_error = encode_shaped(
        script,
        script.type,
        22,
        script_bytes,
        sizeof script_bytes,
        &script_written,
        [](auto& writer, auto& record) { visit_fields(writer, record); }
    );
    OA_CHECK(script_error == WireError::ok);
    OA_CHECK(script_written == 22);
    OA_CHECK(script_bytes[0] == 0x41);
    OA_CHECK(script_bytes[1] == 0x10);
    OA_CHECK(script_bytes[2] == 0x02);
    OA_CHECK(script_bytes[3] == 0xfe);
    OA_CHECK(script_bytes[4] == 0xff);
    OA_CHECK(script_bytes[5] == 1);
    OA_CHECK(script_bytes[6] == 0x01);
    OA_CHECK(script_bytes[9] == 0x04);
    CobStart<0x41> script_back{};
    const auto script_read = decode_shaped(
        script_bytes,
        script_written,
        script.type,
        22,
        &script_back,
        [](auto& reader, auto& record) { visit_fields(reader, record); }
    );
    OA_CHECK(script_read == WireError::ok);
    OA_CHECK(script_back.unit_index == 0x0210);
    OA_CHECK(script_back.function_index == -2);
    OA_CHECK(script_back.argument_count == 1);
    OA_CHECK(script_back.args[0] == 0x04030201u);

    BuilderLink<0x42> link{};
    link.subject_unit_index = 0x1122;
    link.source_unit_index = 0x3344;
    uint8_t link_bytes[5]{};
    std::size_t link_written = 0;
    const auto link_error = encode_shaped(
        link,
        link.type,
        5,
        link_bytes,
        sizeof link_bytes,
        &link_written,
        [](auto& writer, auto& record) { visit_fields(writer, record); }
    );
    OA_CHECK(link_error == WireError::ok);
    OA_CHECK(link_bytes[1] == 0x22);
    OA_CHECK(link_bytes[2] == 0x11);
    OA_CHECK(link_bytes[3] == 0x44);
    OA_CHECK(link_bytes[4] == 0x33);

    PlayerValueRequest<0x43> request{};
    request.value = 0x5a;
    uint8_t request_bytes[2]{};
    std::size_t request_written = 0;
    const auto request_error = encode_shaped(
        request,
        request.type,
        2,
        request_bytes,
        sizeof request_bytes,
        &request_written,
        [](auto& writer, auto& record) { visit_fields(writer, record); }
    );
    OA_CHECK(request_error == WireError::ok);
    OA_CHECK(request_written == 2);
    OA_CHECK(request_bytes[1] == 0x5a);

    Reject<0x44> rejected{};
    rejected.player_id = 0x04030201u;
    rejected.reason = 0x7c;
    uint8_t reject_bytes[6]{};
    std::size_t reject_written = 0;
    const auto reject_error = encode_shaped(
        rejected,
        rejected.type,
        6,
        reject_bytes,
        sizeof reject_bytes,
        &reject_written,
        [](auto& writer, auto& record) { visit_fields(writer, record); }
    );
    OA_CHECK(reject_error == WireError::ok);
    OA_CHECK(reject_bytes[1] == 0x01);
    OA_CHECK(reject_bytes[4] == 0x04);
    OA_CHECK(reject_bytes[5] == 0x7c);
}

void shaped_widths_round_trip() {
    using namespace oa::netgame;
    using namespace oa::netgame::match_records;

    struct Wide {
        int8_t signed_byte;
        int32_t signed_word;
        float measure;
        uint8_t blob[3];
        char name[3];
        uint8_t tail;
    };

    Wide in{};
    in.signed_byte = -5;
    in.signed_word = -2;
    in.measure = 1.0f;
    in.blob[0] = 0x11;
    in.blob[1] = 0x22;
    in.blob[2] = 0x33;
    in.name[0] = 'A';
    in.name[1] = 'B';
    in.name[2] = 'C';
    in.tail = 0x5a;
    constexpr uint16_t length = 17;
    uint8_t bytes[24];
    std::memset(bytes, 0xee, sizeof bytes);
    std::size_t written = 0;
    const auto visit = [](auto& visitor, Wide& record) {
        visitor.i8(record.signed_byte);
        visitor.i32(record.signed_word);
        visitor.f32(record.measure);
        visitor.bytes(record.blob);
        visitor.chars(record.name);
        visitor.u8(record.tail);
    };
    const auto error = encode_shaped(in, 0x3a, length, bytes, length, &written, visit);
    OA_CHECK(error == WireError::ok);
    OA_CHECK(written == length);
    const uint8_t want[] = {
        0x3a,
        0xfb,
        0xfe,
        0xff,
        0xff,
        0xff,
        0x00,
        0x00,
        0x80,
        0x3f,
        0x11,
        0x22,
        0x33,
        'A',
        'B',
        'C',
        0x5a
    };
    for (std::size_t i = 0; i < length; ++i)
        OA_CHECK(bytes[i] == want[i]);
    OA_CHECK(bytes[length] == 0xee);

    Wide back{};
    const auto decoded = decode_shaped(bytes, length, 0x3a, length, &back, visit);
    OA_CHECK(decoded == WireError::ok);
    OA_CHECK(back.signed_byte == -5);
    OA_CHECK(back.signed_word == -2);
    OA_CHECK(back.measure == 1.0f);
    OA_CHECK(back.blob[0] == 0x11);
    OA_CHECK(back.blob[1] == 0x22);
    OA_CHECK(back.blob[2] == 0x33);
    OA_CHECK(back.name[0] == 'A');
    OA_CHECK(back.name[1] == 'B');
    OA_CHECK(back.name[2] == 'C');
    OA_CHECK(back.tail == 0x5a);

    // Three bytes remain after the type, one short of a float, so the float is not written.
    uint8_t tight[8];
    std::memset(tight, 0xee, sizeof tight);
    const float one = 1.0f;
    const auto refused =
        encode_shaped(in, 0x3a, 4, tight, sizeof tight, &written, [&](auto& writer, auto&) {
            writer.f32(one);
        });
    OA_CHECK(refused == WireError::length_mismatch);
    OA_CHECK(tight[4] == 0xee);

    // The float fills the record exactly: reserving one byte more refuses the write.
    uint8_t exact_float[8];
    std::memset(exact_float, 0xee, sizeof exact_float);
    const auto fitted_float =
        encode_shaped(in, 0x3a, 5, exact_float, 5, &written, [&](auto& writer, auto&) {
            writer.f32(one);
        });
    OA_CHECK(fitted_float == WireError::ok);
    OA_CHECK(written == 5);
    OA_CHECK(exact_float[0] == 0x3a);
    OA_CHECK(exact_float[1] == 0x00);
    OA_CHECK(exact_float[2] == 0x00);
    OA_CHECK(exact_float[3] == 0x80);
    OA_CHECK(exact_float[4] == 0x3f);
    OA_CHECK(exact_float[5] == 0xee);

    uint8_t blob_buf[8];
    std::memset(blob_buf, 0xee, sizeof blob_buf);
    const auto blob_refused = encode_shaped(
        in, 0x3a, 3, blob_buf, sizeof blob_buf, &written, [&](auto& writer, Wide& record) {
            writer.bytes(record.blob);
        }
    );
    OA_CHECK(blob_refused == WireError::length_mismatch);
    OA_CHECK(blob_buf[3] == 0xee);

    uint8_t name_buf[8];
    std::memset(name_buf, 0xee, sizeof name_buf);
    const auto name_refused = encode_shaped(
        in, 0x3a, 3, name_buf, sizeof name_buf, &written, [&](auto& writer, Wide& record) {
            writer.chars(record.name);
        }
    );
    OA_CHECK(name_refused == WireError::length_mismatch);
    OA_CHECK(name_buf[3] == 0xee);
}

void shaped_write_stops_at_the_length() {
    using namespace oa::netgame;
    using namespace oa::netgame::match_records;
    uint8_t none[4];
    std::memset(none, 0xee, sizeof none);
    std::size_t written = 0;
    const auto empty =
        encode_shaped(FeatureEvent<0x3a>{}, 0x3a, 0, none, sizeof none, &written, [](auto&, auto&) {
        });
    OA_CHECK(empty == WireError::zero_length_record);

    uint8_t one[1]{};
    const auto type_only =
        encode_shaped(FeatureEvent<0x3a>{}, 0x3a, 1, one, sizeof one, &written, [](auto&, auto&) {
        });
    OA_CHECK(type_only == WireError::ok);
    OA_CHECK(written == 1);
    OA_CHECK(one[0] == 0x3a);

    FeatureEvent<0x3a> event{};
    event.action = 0xfd;
    event.x = 0x1234;
    event.y = 0x00ab;
    uint8_t exact[6]{};
    const auto fitted = encode_shaped(
        event, event.type, 6, exact, sizeof exact, &written, [](auto& writer, auto& record) {
            visit_fields(writer, record);
        }
    );
    OA_CHECK(fitted == WireError::ok);
    uint8_t tight[5]{};
    const auto short_buffer = encode_shaped(
        event, event.type, 6, tight, sizeof tight, &written, [](auto& writer, auto& record) {
            visit_fields(writer, record);
        }
    );
    OA_CHECK(short_buffer == WireError::buffer_too_small);

    uint8_t past[8];
    std::memset(past, 0xee, sizeof past);
    const auto overrun =
        encode_shaped(event, event.type, 4, past, sizeof past, &written, [](auto& writer, auto&) {
            const uint32_t word = 0x11223344u;
            writer.u32(word);
        });
    OA_CHECK(overrun == WireError::length_mismatch);
    OA_CHECK(past[4] == 0xee);

    uint8_t filled[4];
    std::memset(filled, 0xee, sizeof filled);
    const auto extra = encode_shaped(
        event, event.type, 2, filled, sizeof filled, &written, [](auto& writer, auto&) {
            const uint8_t first = 0x11;
            const uint8_t second = 0x22;
            writer.u8(first);
            writer.u8(second);
        }
    );
    OA_CHECK(extra == WireError::length_mismatch);
    OA_CHECK(filled[2] == 0xee);

    uint8_t wide[8];
    std::memset(wide, 0xee, sizeof wide);
    const auto half =
        encode_shaped(event, event.type, 2, wide, sizeof wide, &written, [](auto& writer, auto&) {
            const uint16_t word = 0x3344;
            writer.u16(word);
        });
    OA_CHECK(half == WireError::length_mismatch);
    OA_CHECK(wide[2] == 0xee);
}

} // namespace

int main() {
    odd_seat_ids();
    odd_seat_walks();
    odd_host_mark();
    odd_highest_id();
    made_up_phase_and_length();
    shaped_record_uses_the_callers_type();
    shaped_other_bodies_keep_their_fields();
    shaped_widths_round_trip();
    shaped_write_stops_at_the_length();
    return oa::test::check_exit_status();
}
