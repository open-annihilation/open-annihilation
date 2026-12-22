// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/ui/traffic_readout.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>

namespace oa::ui::traffic_readout {
namespace {

// A bar is full at this rate, in bytes a second.
constexpr uint32_t kBarFullRate = 5600;
constexpr uint32_t kFullPercent = 100;
constexpr uint32_t kTicksPerSecond = 30;
// Rates are sampled again once more than this many ticks have passed.
constexpr uint32_t kResampleAfter = 30;
// The bar's right edge less its left, and its bottom edge less its top.
constexpr int kBarSpanX = 64;
constexpr int kBarSpanY = 8;
// Game pixels between a bar's bottom and the next label.
constexpr int kUnderBar = 1;
constexpr std::size_t kLabelBytes = 32;
constexpr double kBytesToKilobytes = 0.001;
constexpr int kChannels = 2;
constexpr const char* kSendLabel = "Send - %1.1f K/s";
constexpr const char* kReceiveLabel = "Receive - %1.1f K/s";

/// Returns whether a 32-bit field fits in the record.
bool field_fits(uint32_t record_bytes, Field field) {
    return static_cast<uint64_t>(field.offset) + sizeof(uint32_t) <= record_bytes;
}

/// Reads one counter, or zero when the field does not fit.
uint32_t read_u32(const uint8_t* record, uint32_t record_bytes, Field field) {
    if (record == nullptr || !field_fits(record_bytes, field))
        return 0;
    uint32_t value = 0;
    std::memcpy(&value, record + field.offset, sizeof value);
    return value;
}

/// Writes one counter when the field fits, and leaves the record alone otherwise.
void write_u32(uint8_t* record, uint32_t record_bytes, Field field, uint32_t value) {
    if (record == nullptr || !field_fits(record_bytes, field))
        return;
    std::memcpy(record + field.offset, &value, sizeof value);
}

/// Returns the bytes-a-second rate of a counter since its sample.
uint32_t rate_since(uint32_t current, uint32_t sampled, uint32_t elapsed) {
    return (current * kTicksPerSecond - sampled * kTicksPerSecond) / elapsed;
}

/// 32-bit product, so a large rate keeps its low bits.
int32_t mul32(int32_t a, int32_t b) {
    return static_cast<int32_t>(static_cast<uint32_t>(a) * static_cast<uint32_t>(b));
}

/// 32-bit sum.
int32_t add32(int32_t a, int32_t b) {
    return static_cast<int32_t>(static_cast<uint32_t>(a) + static_cast<uint32_t>(b));
}

/// 32-bit difference.
int32_t sub32(int32_t a, int32_t b) {
    return static_cast<int32_t>(static_cast<uint32_t>(a) - static_cast<uint32_t>(b));
}

/// Fills an inclusive rectangle of game pixels through the painter.
void fill_game(
    const Place& place, const Canvas& canvas, int x1, int y1, int x2, int y2, uint32_t color
) {
    const int scale = std::max(place.scale, 1);
    canvas.fill(
        canvas.user,
        place.origin_x + x1 * scale,
        place.origin_y + y1 * scale,
        (x2 - x1 + 1) * scale,
        (y2 - y1 + 1) * scale,
        color
    );
}

/// Draws one bar's outline and, when the rate is in range, its fill.
void draw_bar(const Place& place, const Canvas& canvas, int y, uint32_t rate, uint32_t color) {
    const int32_t x1 = place.label_x;
    const int32_t y1 = y;
    const int32_t x2 = place.label_x + kBarSpanX;
    const int32_t y2 = y + kBarSpanY;
    fill_game(place, canvas, x1, y1, x2, y1, color);
    fill_game(place, canvas, x2, y1, x2, y2, color);
    fill_game(place, canvas, x1, y2, x2, y2, color);
    fill_game(place, canvas, x1, y1, x1, y2, color);
    const uint32_t raw = rate * kFullPercent / kBarFullRate;
    int32_t percent = static_cast<int32_t>(raw);
    if (percent > static_cast<int32_t>(kFullPercent) - 1)
        percent = static_cast<int32_t>(kFullPercent);
    if (percent > 0) {
        const int32_t filled =
            add32(mul32(sub32(x2, x1), percent) / static_cast<int32_t>(kFullPercent), x1);
        fill_game(place, canvas, x1, y1, filled, y2, color);
    }
}

} // namespace

void sample_rates(
    uint8_t* record,
    uint32_t record_bytes,
    const Counters& counters,
    uint32_t now_time,
    uint32_t* send_rate,
    uint32_t* receive_rate
) {
    uint32_t send = 0;
    uint32_t receive = 0;
    if (record != nullptr) {
        const uint32_t elapsed = now_time - read_u32(record, record_bytes, counters.sample_time);
        if (elapsed > kResampleAfter) {
            const uint32_t sent = read_u32(record, record_bytes, counters.sent_bytes);
            const uint32_t received = read_u32(record, record_bytes, counters.received_bytes);
            send = rate_since(
                sent, read_u32(record, record_bytes, counters.sampled_sent_bytes), elapsed
            );
            receive = rate_since(
                received, read_u32(record, record_bytes, counters.sampled_received_bytes), elapsed
            );
            write_u32(record, record_bytes, counters.send_rate, send);
            write_u32(record, record_bytes, counters.receive_rate, receive);
            write_u32(record, record_bytes, counters.sampled_sent_bytes, sent);
            write_u32(record, record_bytes, counters.sampled_received_bytes, received);
            write_u32(record, record_bytes, counters.sample_time, now_time);
        } else {
            send = read_u32(record, record_bytes, counters.send_rate);
            receive = read_u32(record, record_bytes, counters.receive_rate);
        }
    }
    if (send_rate != nullptr)
        *send_rate = send;
    if (receive_rate != nullptr)
        *receive_rate = receive;
}

void draw_rates(
    uint8_t* record,
    uint32_t record_bytes,
    const Counters& counters,
    uint32_t now_time,
    const Place& place,
    const Canvas& canvas,
    uint32_t label_color,
    uint32_t bar_color,
    double (*round_label)(double)
) {
    if (canvas.font_height == nullptr || canvas.text == nullptr || canvas.fill == nullptr)
        return;
    uint32_t rates[kChannels]{};
    sample_rates(record, record_bytes, counters, now_time, &rates[0], &rates[1]);
    const int scale = std::max(place.scale, 1);
    const int font_height = canvas.font_height(canvas.user);
    const char* formats[kChannels] = {kSendLabel, kReceiveLabel};
    int y = -place.label_rise;
    for (int channel = 0; channel < kChannels; ++channel) {
        char label[kLabelBytes];
        const double kilobytes = static_cast<double>(rates[channel]) * kBytesToKilobytes;
        std::snprintf(
            label, sizeof label, formats[channel], round_label ? round_label(kilobytes) : kilobytes
        );
        canvas.text(
            canvas.user,
            place.origin_x + place.label_x * scale,
            place.origin_y + y * scale,
            label,
            label_color
        );
        y += font_height;
        draw_bar(place, canvas, y, rates[channel], bar_color);
        y += kBarSpanY + kUnderBar;
    }
}

} // namespace oa::ui::traffic_readout
