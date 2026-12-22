// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Send and receive rates drawn as two labels and two bars. The counters and
// the place they are drawn are the caller's: a table of field offsets names
// where each counter sits, and a place names the origin, the inset and the
// scale. No placement or record from one game is built in.
#pragma once

#include <cstdint>

namespace oa::ui::traffic_readout {

/// Where one 32-bit counter sits in the caller's record.
struct Field {
    uint16_t offset{};
};

/// The counters a rate sample reads and writes. Each field is an offset in
/// the record the caller passes. A field that does not fit is read as zero
/// and left unwritten.
struct Counters {
    Field sent_bytes{};
    Field received_bytes{};
    Field sampled_sent_bytes{};
    Field sampled_received_bytes{};
    Field send_rate{};
    Field receive_rate{};
    Field sample_time{};
};

/// Where the labels and bars are drawn, in the game's pixels, then scaled
/// into the painter. `origin_x` and `origin_y` are the painter point the
/// game's origin maps to. `label_x` is the labels' left edge in game pixels
/// from that origin, and `label_rise` is how far the first label sits above
/// it. `scale` is painter pixels to one game pixel.
struct Place {
    int origin_x{};
    int origin_y{};
    int label_x{};
    int label_rise{};
    int scale{1};
};

/// The painter the labels and bars are drawn through. Each callback may be
/// null, and then nothing is drawn.
struct Canvas {
    void* user{};
    /// Returns the font height in game pixels.
    int (*font_height)(void* user){};
    /// Draws one label at a painter point.
    void (*text)(void* user, int x, int y, const char* text, uint32_t color){};
    /// Fills a painter rectangle of the given width and height.
    void (*fill)(void* user, int x, int y, int width, int height, uint32_t color){};
};

/// Samples the send and receive rates into the caller's record.
///
/// When more than 30 time ticks have passed since the stored sample, each
/// rate becomes the 32-bit change in its byte counter times 30, divided by
/// the elapsed ticks, and the sample, the rates and the sample time are
/// stored. Otherwise the stored rates are kept. A null record yields two
/// zero rates and writes nothing.
///
/// @param record the caller's counters, or null
/// @param record_bytes size of `record` in bytes
/// @param counters offsets of the counters inside `record`
/// @param now_time the time of this sample, in the same ticks as the stored
///        sample time
/// @param send_rate receives the send rate in bytes a second; may be null
/// @param receive_rate receives the receive rate in bytes a second; may be null
/// @quirk A counter that has fallen below its stored sample wraps in 32 bits.
/// @quirk A field that does not fit in `record` reads as zero and is not written.
void sample_rates(
    uint8_t* record,
    uint32_t record_bytes,
    const Counters& counters,
    uint32_t now_time,
    uint32_t* send_rate,
    uint32_t* receive_rate
);

/// Samples the rates and draws the send and receive labels and bars.
///
/// The labels read "Send - x K/s" and "Receive - x K/s", the rate in
/// thousands of bytes a second with one decimal. The first label sits
/// `label_rise` game pixels above the place's origin, and the second starts
/// one pixel under the first bar. Each label is followed, one font height
/// lower, by a bar 65 pixels wide and 9 high, outlined in `bar_color` and
/// filled in it from the left to the rate's share of 5600 bytes a second.
///
/// @param record the caller's counters, or null when there is no connection
/// @param record_bytes size of `record` in bytes
/// @param counters offsets of the counters inside `record`
/// @param now_time the time of this sample, in the same ticks as the stored
///        sample time
/// @param place where the labels and bars sit, and the painter scale
/// @param canvas the painter; a null font-height, text or fill callback
///        draws nothing and does not sample
/// @param label_color colour passed to the text callback
/// @param bar_color colour passed to the fill callback
/// @param round_label optional rounding of kilobytes per second before printing
///        one decimal place, leaving the sampled rates and bars unchanged
/// @quirk With no record both rates read 0.0 and the bars stay empty outlines.
/// @quirk The share of a bar is the low 32 bits of the rate times 100, divided
///        by 5600. A share above 99 fills the bar. A share of zero leaves the
///        outline empty.
/// @quirk A scale below 1 draws at one painter pixel per game pixel.
void draw_rates(
    uint8_t* record,
    uint32_t record_bytes,
    const Counters& counters,
    uint32_t now_time,
    const Place& place,
    const Canvas& canvas,
    uint32_t label_color,
    uint32_t bar_color,
    double (*round_label)(double) = nullptr
);

} // namespace oa::ui::traffic_readout
