// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The traffic readout over two made-up record shapes. The shapes differ in
// size, channel stride and every field offset, and neither is a game's
// traffic counters.
#include "oa/ui/traffic_readout.hpp"

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <source_location>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

namespace tr = oa::ui::traffic_readout;

void check(
    bool passed,
    const std::string& message,
    std::source_location location = std::source_location::current()
) {
    if (!passed)
        throw std::runtime_error(
            std::string{location.file_name()} + ":" + std::to_string(location.line()) + ": " +
            message
        );
}

#pragma pack(push, 1)

// Three counters packed on a 12-byte stride, then the sample time.
struct NarrowChannel {
    uint32_t bytes{};
    uint32_t sampled{};
    uint32_t rate{};
};

struct NarrowRecord {
    NarrowChannel channels[2]{};
    uint32_t sample_time{};
    uint8_t guard{};
};

// A 9-byte lead, then channels on a 20-byte stride with a 5-byte gap before
// each counter, so a read at the start of the record is not a counter.
struct WideChannel {
    uint8_t gap[5]{};
    uint32_t bytes{};
    uint32_t sampled{};
    uint32_t rate{};
    uint8_t tail[3]{};
};

struct WideRecord {
    uint8_t lead[9]{};
    WideChannel channels[2]{};
    uint8_t mid[2]{};
    uint32_t sample_time{};
    uint8_t guard{};
};

#pragma pack(pop)

static_assert(sizeof(NarrowChannel) != sizeof(WideChannel));
static_assert(sizeof(NarrowRecord) != sizeof(WideRecord));
static_assert(offsetof(NarrowRecord, channels) != offsetof(WideRecord, channels));
static_assert(offsetof(NarrowChannel, bytes) != offsetof(WideChannel, bytes));
static_assert(offsetof(NarrowRecord, sample_time) != offsetof(WideRecord, sample_time));

struct Text {
    int x{};
    int y{};
    std::string text{};
    uint32_t color{};
};

struct Fill {
    int x{};
    int y{};
    int width{};
    int height{};
    uint32_t color{};

    bool operator==(const Fill&) const = default;
};

struct Painter {
    int font_height{11};
    std::vector<Text> texts{};
    std::vector<Fill> fills{};
};

tr::Canvas canvas_of(Painter& painter) {
    tr::Canvas canvas{};
    canvas.user = &painter;
    canvas.font_height = [](void* user) { return static_cast<Painter*>(user)->font_height; };
    canvas.text = [](void* user, int x, int y, const char* text, uint32_t color) {
        static_cast<Painter*>(user)->texts.push_back({x, y, text, color});
    };
    canvas.fill = [](void* user, int x, int y, int width, int height, uint32_t color) {
        static_cast<Painter*>(user)->fills.push_back({x, y, width, height, color});
    };
    return canvas;
}

template <typename Record>
tr::Counters counters_of() {
    tr::Counters counters{};
    counters.sent_bytes = {static_cast<uint16_t>(offsetof(Record, channels[0].bytes))};
    counters.received_bytes = {static_cast<uint16_t>(offsetof(Record, channels[1].bytes))};
    counters.sampled_sent_bytes = {static_cast<uint16_t>(offsetof(Record, channels[0].sampled))};
    counters.sampled_received_bytes = {
        static_cast<uint16_t>(offsetof(Record, channels[1].sampled))
    };
    counters.send_rate = {static_cast<uint16_t>(offsetof(Record, channels[0].rate))};
    counters.receive_rate = {static_cast<uint16_t>(offsetof(Record, channels[1].rate))};
    counters.sample_time = {static_cast<uint16_t>(offsetof(Record, sample_time))};
    return counters;
}

template <typename Record>
void expect_untouched(const Record& before, const Record& after, const tr::Counters& counters) {
    const auto* prior = reinterpret_cast<const uint8_t*>(&before);
    const auto* got = reinterpret_cast<const uint8_t*>(&after);
    bool named[sizeof(Record)]{};
    const tr::Field fields[] = {
        counters.sent_bytes,
        counters.received_bytes,
        counters.sampled_sent_bytes,
        counters.sampled_received_bytes,
        counters.send_rate,
        counters.receive_rate,
        counters.sample_time,
    };
    for (const tr::Field field : fields) {
        for (uint16_t byte = 0; byte < sizeof(uint32_t); ++byte)
            named[static_cast<std::size_t>(field.offset) + byte] = true;
    }
    for (std::size_t index = 0; index < sizeof(Record); ++index) {
        if (!named[index])
            check(prior[index] == got[index], "byte " + std::to_string(index) + " changed");
    }
}

bool outlined(const Painter& painter, std::size_t first, int x, int y, int scale, uint32_t color) {
    if (painter.fills.size() < first + 4)
        return false;
    const Fill top{x, y, 65 * scale, scale, color};
    const Fill right{x + 64 * scale, y, scale, 9 * scale, color};
    const Fill bottom{x, y + 8 * scale, 65 * scale, scale, color};
    const Fill left{x, y, scale, 9 * scale, color};
    return painter.fills[first] == top && painter.fills[first + 1] == right &&
           painter.fills[first + 2] == bottom && painter.fills[first + 3] == left;
}

// 5600 and 11200 bytes over 60 ticks: 2800 and 5600 bytes a second.
template <typename Record>
void sample_both_rates(Record& record) {
    std::memset(&record, 0xa5, sizeof record);
    record.channels[0].bytes = 5600;
    record.channels[1].bytes = 11200;
    record.channels[0].sampled = 0;
    record.channels[1].sampled = 0;
    record.channels[0].rate = 0;
    record.channels[1].rate = 0;
    record.sample_time = 0;
    record.guard = 0x5a;
    const Record before = record;
    const tr::Counters counters = counters_of<Record>();
    uint32_t send = 1;
    uint32_t receive = 1;
    tr::sample_rates(
        reinterpret_cast<uint8_t*>(&record), sizeof record, counters, 60, &send, &receive
    );
    check(send == 2800 && receive == 5600, "rates");
    check(record.channels[0].rate == 2800 && record.channels[1].rate == 5600, "stored rates");
    check(record.channels[0].sampled == 5600 && record.channels[1].sampled == 11200, "samples");
    check(record.sample_time == 60, "sample time");
    check(record.guard == 0x5a, "guard");
    expect_untouched(before, record, counters);
}

void test_two_shapes() {
    check(
        counters_of<NarrowRecord>().sent_bytes.offset !=
            counters_of<WideRecord>().sent_bytes.offset,
        "shapes share a send offset"
    );
    NarrowRecord narrow{};
    WideRecord wide{};
    sample_both_rates(narrow);
    sample_both_rates(wide);
    check(wide.lead[0] == 0xa5 && wide.channels[0].gap[0] == 0xa5, "wide lead");
}

// Thirty ticks keeps the stored rate. Thirty-one samples again.
void test_sample_boundary() {
    const tr::Counters counters = counters_of<NarrowRecord>();
    NarrowRecord kept{};
    kept.channels[0].bytes = 9000;
    kept.channels[0].rate = 7;
    kept.sample_time = 100;
    tr::sample_rates(
        reinterpret_cast<uint8_t*>(&kept), sizeof kept, counters, 130, nullptr, nullptr
    );
    check(kept.channels[0].rate == 7 && kept.sample_time == 100, "elapsed 30");
    NarrowRecord again{};
    again.channels[0].bytes = 310;
    again.sample_time = 100;
    uint32_t send = 0;
    tr::sample_rates(
        reinterpret_cast<uint8_t*>(&again), sizeof again, counters, 131, &send, nullptr
    );
    check(send == 300 && again.channels[0].rate == 300 && again.sample_time == 131, "elapsed 31");
}

// A field past the record reads as zero and is not written.
void test_short_record() {
    NarrowRecord record{};
    record.channels[0].bytes = 5600;
    record.sample_time = 0;
    const tr::Counters counters = counters_of<NarrowRecord>();
    const uint32_t bytes = counters.sent_bytes.offset + sizeof(uint32_t);
    uint32_t send = 9;
    uint32_t receive = 9;
    tr::sample_rates(reinterpret_cast<uint8_t*>(&record), bytes, counters, 60, &send, &receive);
    check(send == 2800 && receive == 0, "short rates");
    check(record.sample_time == 0 && record.channels[0].rate == 0, "short writes");
    uint8_t marked[sizeof(NarrowRecord)];
    std::memset(marked, 0xa5, sizeof marked);
    tr::sample_rates(marked, 0, counters, 60, &send, &receive);
    check(send == 0 && receive == 0, "empty record rates");
    bool intact = true;
    for (uint8_t byte : marked)
        intact = intact && byte == 0xa5;
    check(intact, "empty record written");
    tr::sample_rates(nullptr, sizeof record, counters, 60, &send, &receive);
    check(send == 0 && receive == 0, "null record");
}

tr::Place place_at(int scale) {
    tr::Place place{};
    place.origin_x = 10;
    place.origin_y = 200;
    place.label_x = 7;
    place.label_rise = 40;
    place.scale = scale;
    return place;
}

// Labels at the caller's origin, not a game's battlefield, and a half bar.
void test_draw_place() {
    constexpr uint32_t kLabel = 0x11;
    constexpr uint32_t kBar = 0x22;
    NarrowRecord record{};
    record.channels[0].bytes = 5600;
    Painter painter;
    tr::draw_rates(
        reinterpret_cast<uint8_t*>(&record),
        sizeof record,
        counters_of<NarrowRecord>(),
        60,
        place_at(1),
        canvas_of(painter),
        kLabel,
        kBar
    );
    check(painter.texts.size() == 2 && painter.fills.size() == 9, "draw count");
    check(painter.texts[0].text == "Send - 2.8 K/s", "send text");
    check(painter.texts[0].x == 17 && painter.texts[0].y == 160, "send place");
    check(painter.texts[0].color == kLabel, "label colour");
    check(outlined(painter, 0, 17, 171, 1, kBar), "send outline");
    check((painter.fills[4] == Fill{17, 171, 33, 9, kBar}), "half bar");
    check(painter.texts[1].text == "Receive - 0.0 K/s", "receive text");
    check(painter.texts[1].x == 17 && painter.texts[1].y == 180, "receive place");
    check(outlined(painter, 5, 17, 191, 1, kBar), "receive outline");
}

// Two painter pixels to the game's pixel, and a full receive bar.
void test_draw_scaled() {
    constexpr uint32_t kBar = 0xffffffff;
    WideRecord record{};
    std::memset(&record, 0xa5, sizeof record);
    record.channels[0].bytes = 0;
    record.channels[1].bytes = 11200;
    record.channels[0].sampled = 0;
    record.channels[1].sampled = 0;
    record.channels[0].rate = 0;
    record.channels[1].rate = 0;
    record.sample_time = 0;
    Painter painter;
    painter.font_height = 11;
    tr::draw_rates(
        reinterpret_cast<uint8_t*>(&record),
        sizeof record,
        counters_of<WideRecord>(),
        60,
        place_at(2),
        canvas_of(painter),
        kBar,
        kBar
    );
    check(painter.texts.size() == 2 && painter.fills.size() == 9, "scaled count");
    check(painter.texts[0].text == "Send - 0.0 K/s" && painter.texts[0].x == 24, "scaled send");
    check(painter.texts[0].y == 120 && painter.texts[0].color == kBar, "scaled send y");
    check(
        painter.texts[1].text == "Receive - 5.6 K/s" && painter.texts[1].y == 160, "scaled receive"
    );
    check(outlined(painter, 4, 24, 182, 2, kBar), "scaled outline");
    check((painter.fills[8] == Fill{24, 182, 130, 18, kBar}), "full bar");
    check(record.lead[0] == 0xa5 && record.guard == 0xa5, "wide bytes");
}

// The first sample after a counter falls below its sample fills the bar.
void test_wrapped_rate() {
    NarrowRecord record{};
    record.channels[0].sampled = 5600;
    Painter painter;
    tr::draw_rates(
        reinterpret_cast<uint8_t*>(&record),
        sizeof record,
        counters_of<NarrowRecord>(),
        60,
        place_at(1),
        canvas_of(painter),
        1,
        2
    );
    check(painter.fills.size() == 9, "wrapped fills");
    check((painter.fills[4] == Fill{17, 171, 65, 9, 2}), "full wrapped bar");
}

// No record draws 0.0 over empty bars and writes nothing. A null painter
// does not sample.
void test_null_record_and_painter() {
    Painter painter;
    tr::draw_rates(
        nullptr, 0, counters_of<NarrowRecord>(), 60, place_at(1), canvas_of(painter), 3, 4
    );
    check(painter.texts.size() == 2 && painter.fills.size() == 8, "null count");
    check(painter.texts[0].text == "Send - 0.0 K/s", "null send");
    check(painter.texts[1].text == "Receive - 0.0 K/s", "null receive");
    NarrowRecord record{};
    record.channels[0].bytes = 5600;
    tr::Canvas blank{};
    tr::draw_rates(
        reinterpret_cast<uint8_t*>(&record),
        sizeof record,
        counters_of<NarrowRecord>(),
        60,
        place_at(0),
        blank,
        3,
        4
    );
    check(record.sample_time == 0 && record.channels[0].rate == 0, "null painter");
}

// Thirty ticks is not a new sample. Sixty is the first. That rate is held
// after the counter moves, and the next sample is at 150 ticks.
void test_rate_held_between_samples() {
    const tr::Counters counters = counters_of<NarrowRecord>();
    NarrowRecord record{};
    record.channels[0].bytes = 3000;
    record.channels[1].bytes = 600;
    uint32_t send = 1;
    uint32_t receive = 1;
    auto* bytes = reinterpret_cast<uint8_t*>(&record);
    tr::sample_rates(bytes, sizeof record, counters, 30, &send, &receive);
    check(send == 0 && receive == 0 && record.sample_time == 0, "thirty ticks");
    tr::sample_rates(bytes, sizeof record, counters, 60, &send, &receive);
    check(send == 1500 && receive == 300 && record.sample_time == 60, "first sample");
    check(record.channels[0].sampled == 3000 && record.channels[1].sampled == 600, "sampled bytes");
    record.channels[0].bytes += 900;
    tr::sample_rates(bytes, sizeof record, counters, 80, &send, &receive);
    check(send == 1500 && record.channels[0].rate == 1500 && record.sample_time == 60, "held");
    tr::sample_rates(bytes, sizeof record, counters, 150, &send, &receive);
    check(send == 300 && receive == 0 && record.sample_time == 150, "next sample");
    check(record.channels[0].sampled == 3900, "resampled bytes");
}

// A sample thirty ticks old returns the stored rates, and the labels print
// them. The byte counters would give another rate if this sampled again.
void test_kept_rates_are_drawn() {
    const tr::Counters counters = counters_of<NarrowRecord>();
    NarrowRecord record{};
    record.channels[0].bytes = 9000;
    record.channels[1].bytes = 9000;
    record.channels[0].rate = 1500;
    record.channels[1].rate = 300;
    record.sample_time = 50;
    uint32_t send = 0;
    uint32_t receive = 0;
    tr::sample_rates(
        reinterpret_cast<uint8_t*>(&record), sizeof record, counters, 80, &send, &receive
    );
    check(send == 1500 && receive == 300, "kept rates");
    check(record.channels[0].rate == 1500 && record.sample_time == 50, "stored rates stay");
    Painter painter;
    tr::draw_rates(
        reinterpret_cast<uint8_t*>(&record),
        sizeof record,
        counters,
        80,
        place_at(1),
        canvas_of(painter),
        1,
        2
    );
    check(painter.texts.size() == 2, "kept labels");
    check(painter.texts[0].text == "Send - 1.5 K/s", "kept send");
    check(painter.texts[1].text == "Receive - 0.3 K/s", "kept receive");
}

void draw_stored_rates(uint32_t send_rate, uint32_t receive_rate, Painter& painter) {
    NarrowRecord record{};
    record.channels[0].rate = send_rate;
    record.channels[1].rate = receive_rate;
    record.sample_time = 40;
    tr::draw_rates(
        reinterpret_cast<uint8_t*>(&record),
        sizeof record,
        counters_of<NarrowRecord>(),
        40,
        place_at(1),
        canvas_of(painter),
        1,
        0x22
    );
}

// 14000 bytes a second is a share of 250 and fills the bar. 2072 is a share
// of 37 and fills part of it. Zero leaves the outline empty.
void test_bar_shares() {
    constexpr uint32_t kBar = 0x22;
    Painter full;
    draw_stored_rates(14000, 0, full);
    check(full.fills.size() == 9, "full count");
    check(outlined(full, 0, 17, 171, 1, kBar), "full outline");
    check((full.fills[4] == Fill{17, 171, 65, 9, kBar}), "share 250");
    check(outlined(full, 5, 17, 191, 1, kBar), "empty receive");
    Painter part;
    draw_stored_rates(2072, 0, part);
    check(part.fills.size() == 9, "part count");
    check((part.fills[4] == Fill{17, 171, 24, 9, kBar}), "share 37");
    Painter empty;
    draw_stored_rates(0, 0, empty);
    check(empty.fills.size() == 8, "share 0");
    check(outlined(empty, 0, 17, 171, 1, kBar), "empty send outline");
    check(outlined(empty, 4, 17, 191, 1, kBar), "empty receive outline");
}

// A scale below 1 draws the same painter pixels as a scale of 1.
void test_scale_below_one() {
    NarrowRecord at_zero{};
    at_zero.channels[0].bytes = 5600;
    at_zero.channels[1].bytes = 11200;
    NarrowRecord at_one = at_zero;
    Painter zero_painter;
    Painter one_painter;
    tr::draw_rates(
        reinterpret_cast<uint8_t*>(&at_zero),
        sizeof at_zero,
        counters_of<NarrowRecord>(),
        60,
        place_at(0),
        canvas_of(zero_painter),
        5,
        6
    );
    tr::draw_rates(
        reinterpret_cast<uint8_t*>(&at_one),
        sizeof at_one,
        counters_of<NarrowRecord>(),
        60,
        place_at(1),
        canvas_of(one_painter),
        5,
        6
    );
    check(zero_painter.texts.size() == one_painter.texts.size(), "scale text count");
    check(zero_painter.fills.size() == one_painter.fills.size(), "scale fill count");
    for (std::size_t index = 0; index < one_painter.texts.size(); ++index) {
        check(zero_painter.texts[index].x == one_painter.texts[index].x, "scale text x");
        check(zero_painter.texts[index].y == one_painter.texts[index].y, "scale text y");
        check(zero_painter.texts[index].text == one_painter.texts[index].text, "scale text");
        check(zero_painter.texts[index].color == one_painter.texts[index].color, "scale colour");
    }
    for (std::size_t index = 0; index < one_painter.fills.size(); ++index)
        check(zero_painter.fills[index] == one_painter.fills[index], "scale fill");
}

} // namespace

int main() {
    try {
        test_two_shapes();
        test_sample_boundary();
        test_short_record();
        test_rate_held_between_samples();
        test_kept_rates_are_drawn();
        test_draw_place();
        test_draw_scaled();
        test_bar_shares();
        test_scale_below_one();
        test_wrapped_rate();
        test_null_record_and_painter();
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
    std::cout << "traffic readout: two shapes, held rate, shares, scale and wrap\n";
    return 0;
}
