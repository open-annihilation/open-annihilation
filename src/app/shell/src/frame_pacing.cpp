// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/app/shell/frame_pacing.hpp"
#include "oa/app/shell/display_frame_pacing.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <limits>
#include <string_view>

namespace oa::app::frame_pacing {

using oa::base::game_loop::normal_game_speed;

namespace {

/// Milliseconds in a second, the divisor scaled_clock takes the clock units by.
constexpr uint32_t kMillisecondsPerSecond = 1000;
/// A clock unit and a half, in thousandths of a unit: scaled_clock's
/// product counts kMillisecondsPerSecond to a unit.
constexpr uint32_t kUnitAndHalfThousandths = kMillisecondsPerSecond * 3 / 2;
/// Runs of paced frames longer than this begin again from their last frame,
/// so the frame count times a second stays far inside 64 bits.
constexpr uint64_t kFramesPerRunLimit = 1'000'000;
/// Game.current_speed is tenths of normal speed.
constexpr double kSpeedTenths = 0.1;
/// Nanoseconds in a millisecond, as a double for the overlay's figures.
constexpr double kNanosecondsPerMillisecondReal = 1.0e6;
/// Text a measure shows before the first whole second.
constexpr std::string_view kNoMeasure = "--";

/// Returns the spread of one measure.
///
/// @param spreads a second's spreads
/// @param measure the measure
/// @return its spread
const MeasureSpread& spread_of(
    const std::array<MeasureSpread, kFrameMeasureCount>& spreads, FrameMeasure measure
) noexcept {
    return spreads[static_cast<std::size_t>(measure)];
}

/// Formats a count over a span as a whole number a second.
///
/// @param count samples in the span
/// @param span_ns the span, nanoseconds, above 0
/// @return the rate, rounded to the nearest whole number
uint64_t per_second(uint32_t count, uint64_t span_ns) noexcept {
    return (static_cast<uint64_t>(count) * kNanosecondsPerSecond + span_ns / 2) / span_ns;
}

/// Writes a text into one of the table's texts, cut short to fit.
///
/// @param[out] out the table's text; its grade is left as it was
/// @param text the text
void set_text(FrameStatsText& out, std::string_view text) noexcept {
    const std::size_t length = std::min(text.size(), out.text.size() - 1);
    std::copy_n(text.data(), length, out.text.data());
    out.text[length] = '\0';
}

/// Writes a whole number into one of the table's texts.
///
/// @param[out] out the table's text; its grade is left as it was
/// @param value the number
void set_number(FrameStatsText& out, uint64_t value) noexcept {
    std::snprintf(out.text.data(), out.text.size(), "%llu", static_cast<unsigned long long>(value));
}

/// Writes a time in milliseconds to two decimals into one of the table's
/// texts, with its grade.
///
/// @param[out] out the table's text
/// @param elapsed_ns the time, nanoseconds
/// @param severity its grade
void set_time(FrameStatsText& out, uint64_t elapsed_ns, TimeSeverity severity) noexcept {
    std::snprintf(
        out.text.data(),
        out.text.size(),
        "%.2f",
        static_cast<double>(elapsed_ns) / kNanosecondsPerMillisecondReal
    );
    out.severity = severity;
}

/// Fills a measure's row: its least, mean and most times.
///
/// @param[out] row the row, its kind and label already set
/// @param spread its samples over the shown second
/// @param shown a whole second has been measured
void set_measure_row(FrameStatsRow& row, const MeasureSpread& spread, bool shown) noexcept {
    if (!shown || spread.count == 0) {
        set_text(row.values[kFrameStatsMeanColumn], kNoMeasure);
        return;
    }
    set_time(row.values[kFrameStatsLeastColumn], spread.least_ns, spread.least_severity);
    const uint64_t mean = spread.total_ns / spread.count;
    set_time(
        row.values[kFrameStatsMeanColumn],
        mean,
        time_severity(mean, spread.allowance_total_ns / spread.count)
    );
    set_time(row.values[kFrameStatsMostColumn], spread.most_ns, spread.most_severity);
}

/// The top two bits of a UTF-8 byte, which tell a continuation byte.
constexpr unsigned kUtf8LeadMask = 0xC0;
/// The top two bits of a UTF-8 continuation byte.
constexpr unsigned kUtf8Continuation = 0x80;
/// What joins the tier and the render driver in the renderer row's label.
constexpr std::string_view kTierDriverJoin = ": ";
/// What the turned view's device's row names it by, before its driver.
constexpr std::string_view kTurnedDeviceName = "3D";
/// The characters one of the table's texts holds, its terminating zero
/// left out.
constexpr std::size_t kTextCharacters = kFrameStatsTextBytes - 1;
/// The most characters a whole number of a type is written in, its sign
/// included.
template <typename Number>
constexpr std::size_t kNumberCharacters = std::numeric_limits<Number>::digits10 + 2;
/// Bytes the display row's mode takes at its widest, two whole numbers and a
/// rate joined by "x" and "@", its terminating zero included.
constexpr std::size_t kModeTextBytes = 2 * kNumberCharacters<int> + kNumberCharacters<long> + 3;
/// Bytes the display row's note takes at its widest before it is cut to
/// fit: the mode, a space and the scale, its terminating zero included.
constexpr std::size_t kNoteTextBytes = kModeTextBytes + kFrameStatsTextBytes;

/// Where the rows of a "+stats" table of one shape sit. The rows that come
/// and go are at kNoRow where the shape has none.
struct RowPlaces {
    std::size_t timings{};       ///< the heading over the timings
    std::size_t mode{};          ///< the game mode
    std::size_t rate{};          ///< the frames a second
    std::size_t first_measure{}; ///< the first measure; the others follow in FrameMeasure's order
    std::size_t units{};         ///< the units in the game
    std::size_t scripts{};       ///< the scripts
    std::size_t renderer{};      ///< the renderer
    std::size_t memory{};        ///< the renderer's adapter's memory
    std::size_t turned_device{}; ///< the turned view's device
    std::size_t turned_memory{}; ///< that device's adapter's memory
    std::size_t display{};       ///< the window and the display
    std::size_t target{};        ///< the draw target
    std::size_t drawn{};         ///< the units drawn
    std::size_t models{};        ///< the units' picture, or the models' textures
};

/// The place of a row a table's shape leaves out.
constexpr std::size_t kNoRow = kFrameStatsRowsMost;

/// Starts the "+stats" table: every row's kind, detail and label, the mode's
/// line, the section headings and the value columns' names.
///
/// @param shape the rows that come and go
/// @param[out] at where each row sits
/// @return the table with its values and notes empty
FrameStatsTable table_rows(const FrameStatsShape& shape, RowPlaces& at) noexcept {
    FrameStatsTable table{};
    table.shape = shape;
    std::size_t next = 0;
    const auto add = [&](FrameStatsRowKind kind,
                         std::string_view label,
                         FrameStatsDetail detail = FrameStatsDetail::kept) {
        auto& row = table.rows[next];
        row.kind = kind;
        row.detail = detail;
        set_text(row.label, label);
        return next++;
    };
    at.mode = add(FrameStatsRowKind::mode, "");
    at.timings = add(FrameStatsRowKind::heading, "Timings");
    auto& names = table.rows[at.timings].values;
    set_text(names[kFrameStatsLeastColumn], "min");
    set_text(names[kFrameStatsMeanColumn], "avg");
    set_text(names[kFrameStatsMostColumn], "max");
    at.rate = add(FrameStatsRowKind::rate, "FPS");
    constexpr std::array<std::string_view, kFrameMeasureCount> kNames{
        "frame", "work", "tick", "draw", "present"
    };
    at.first_measure = next;
    for (std::size_t measure = 0; measure < kFrameMeasureCount; ++measure)
        add(FrameStatsRowKind::measure,
            kNames[measure],
            measure == static_cast<std::size_t>(FrameMeasure::work) ? FrameStatsDetail::work
                                                                    : FrameStatsDetail::kept);
    at.units = add(FrameStatsRowKind::count, "units");
    at.scripts = add(FrameStatsRowKind::count, "scripts");
    add(FrameStatsRowKind::heading, "Drawing");
    at.renderer = add(FrameStatsRowKind::renderer, "");
    at.memory =
        shape.memory ? add(FrameStatsRowKind::memory, "", FrameStatsDetail::memory) : kNoRow;
    at.turned_device =
        shape.turned_device
            ? add(FrameStatsRowKind::turned_device, "", FrameStatsDetail::turned_device)
            : kNoRow;
    at.turned_memory = shape.turned_device && shape.turned_memory
                           ? add(FrameStatsRowKind::memory, "", FrameStatsDetail::memory)
                           : kNoRow;
    at.display = add(FrameStatsRowKind::display, "", FrameStatsDetail::display);
    at.target = add(FrameStatsRowKind::target, "", FrameStatsDetail::target);
    at.drawn = add(FrameStatsRowKind::count, "drawn", FrameStatsDetail::drawn);
    at.models = add(
        FrameStatsRowKind::count, shape.textures ? "textures" : "models", FrameStatsDetail::models
    );
    table.row_count = next;
    return table;
}

/// Returns the shape of the table a renderer's rows and a game's notes give.
///
/// @param renderer the renderer, the turned view's device and their memory
/// @param notes the rates and counts
/// @return the rows that come and go
FrameStatsShape
shape_of(const FrameStatsRenderer& renderer, const FrameStatsNotes& notes) noexcept {
    FrameStatsShape shape{};
    shape.textures = notes.textures_shown;
    shape.memory = renderer.memory.shown;
    shape.turned_device = renderer.turned_device;
    shape.turned_memory = renderer.turned_device && renderer.turned_memory.shown;
    return shape;
}

/// A row's label joined from parts, a byte longer than a text holds, so
/// that the cut can see whether the character at the limit goes on past it.
struct JoinedLabel {
    std::array<char, kTextCharacters + 1> bytes{}; ///< the parts so far
    std::size_t length{};                          ///< bytes of them

    /// Adds a part, cut where the bytes end.
    ///
    /// @param part the part
    void append(std::string_view part) noexcept {
        const std::size_t taken = std::min(part.size(), bytes.size() - length);
        std::copy_n(part.data(), taken, bytes.data() + length);
        length += taken;
    }

    /// Returns the label cut to one of the table's texts, never inside a
    /// character.
    ///
    /// @return the label
    [[nodiscard]] std::string_view whole() const noexcept {
        return whole_characters({bytes.data(), length}, kTextCharacters);
    }
};

/// Fills the renderer row: the tier and the driver as its label, and the
/// adapter, or a limit the tier draws within, as its note, each cut to one
/// of the table's texts, never inside a character.
///
/// @param[out] row the row, its kind already set
/// @param renderer the renderer to name
void set_renderer_row(FrameStatsRow& row, const FrameStatsRenderer& renderer) noexcept {
    JoinedLabel label{};
    label.append(renderer.tier);
    if (!renderer.driver.empty()) {
        label.append(kTierDriverJoin);
        label.append(renderer.driver);
    }
    set_text(row.label, label.whole());
    set_text(
        row.note,
        whole_characters(
            renderer.limit.empty() ? renderer.adapter : renderer.limit, kTextCharacters
        )
    );
}

/// Fills the turned view's device's row: "3D" and the device's driver as
/// its label, and the device's adapter as its note, each cut to one of the
/// table's texts, never inside a character.
///
/// @param[out] row the row, its kind already set
/// @param renderer the device to name
void set_turned_device_row(FrameStatsRow& row, const FrameStatsRenderer& renderer) noexcept {
    JoinedLabel label{};
    label.append(kTurnedDeviceName);
    if (!renderer.turned_driver.empty()) {
        label.append(kTierDriverJoin);
        label.append(renderer.turned_driver);
    }
    set_text(row.label, label.whole());
    set_text(row.note, whole_characters(renderer.turned_adapter, kTextCharacters));
}

/// Returns a scale as the display row writes it: at most two decimals,
/// without trailing zeros or a trailing point, and an "x", as "2x" or
/// "1.25x".
///
/// @param scale the scale, above 0
/// @param[out] out where the text goes
/// @param bytes the bytes `out` holds, its terminating zero included
void write_scale(float scale, char* out, std::size_t bytes) noexcept {
    std::array<char, kFrameStatsTextBytes> digits{};
    std::snprintf(digits.data(), digits.size(), "%.2f", static_cast<double>(scale));
    std::string_view text{digits.data()};
    if (const auto point = text.find('.'); point != std::string_view::npos) {
        while (text.size() > point + 1 && text.back() == '0')
            text.remove_suffix(1);
        if (text.size() == point + 1)
            text.remove_suffix(1);
    }
    std::snprintf(out, bytes, "%.*sx", static_cast<int>(text.size()), text.data());
}

/// Returns the span a history's columns share.
///
/// @param history the latest frames
/// @return its seconds, held to 1 to kMostFrameGraphSeconds
uint32_t graph_seconds(const FrameHistory& history) noexcept {
    return std::clamp<uint32_t>(history.seconds, 1, kMostFrameGraphSeconds);
}

/// Returns the frame graph's column a time lies in.
///
/// @param time_ns nanoseconds from the first frame's start
/// @param span_ns the span the graph's columns share, above 0
/// @return the column, numbered from 0
uint64_t graph_column(uint64_t time_ns, uint64_t span_ns) noexcept {
    return time_ns / span_ns * kFrameGraphColumns +
           time_ns % span_ns * kFrameGraphColumns / span_ns;
}

/// Counts the frame graph's columns whose middle lies at or before a time.
///
/// @param time_ns nanoseconds from the first frame's start
/// @param span_ns the span the graph's columns share, above 0
/// @return the columns, from column 0
uint64_t middles_by(uint64_t time_ns, uint64_t span_ns) noexcept {
    // Column c's middle lies (2c + 1) / (2 * kFrameGraphColumns) spans in.
    constexpr uint64_t kHalfColumns = 2 * kFrameGraphColumns;
    return time_ns / span_ns * kFrameGraphColumns +
           (time_ns % span_ns * kHalfColumns + span_ns) / (2 * span_ns);
}

} // namespace

uint64_t
paced_frame_due(uint64_t run_start_ns, uint64_t frame, uint32_t frames_per_second) noexcept {
    return run_start_ns + frame * kNanosecondsPerSecond / frames_per_second;
}

uint64_t next_clock_unit_middle(uint64_t time_ns) noexcept {
    const uint64_t milliseconds = time_ns / kNanosecondsPerMillisecond;
    // How far into its unit the clock's millisecond lies, in thousandths of
    // a unit: the remainder of scaled_clock's product, which wraps at 32 bits.
    const uint32_t into =
        static_cast<uint32_t>(milliseconds) * kTicksPerSecond % kMillisecondsPerSecond;
    // The next unit's middle lies a unit and a half, less that far, after
    // the millisecond; a thousandth of a unit is 1 / kTicksPerSecond ms.
    const uint64_t to_middle = kUnitAndHalfThousandths - into;
    return milliseconds * kNanosecondsPerMillisecond +
           to_middle * kNanosecondsPerMillisecond / kTicksPerSecond;
}

uint64_t begin_paced_frame(FramePacer& pacer, uint64_t now_ns) noexcept {
    pacer.frame_start_ns = now_ns;
    const bool paced = pacer.started && pacer.frames_per_second != 0;
    if (paced) {
        const uint64_t due =
            paced_frame_due(pacer.run_start_ns, pacer.frames_in_run, pacer.frames_per_second);
        const uint64_t period = kNanosecondsPerSecond / pacer.frames_per_second;
        if (now_ns >= due && now_ns - due < period) {
            pacer.frame_start_ns = due;
            return due;
        }
    }
    pacer.run_start_ns = now_ns;
    pacer.frames_in_run = 0;
    pacer.started = true;
    return now_ns;
}

uint64_t end_paced_frame(FramePacer& pacer, uint64_t now_ns, uint32_t frames_per_second) noexcept {
    if (frames_per_second == 0) {
        pacer.frames_per_second = 0;
        return 0;
    }
    if (frames_per_second != pacer.frames_per_second || !pacer.started) {
        pacer.frames_per_second = frames_per_second;
        pacer.run_start_ns = pacer.started ? pacer.frame_start_ns : now_ns;
        pacer.frames_in_run = 0;
    }
    uint64_t due = 0;
    if (frames_per_second == kTicksPerSecond) {
        // One frame a clock unit: the next is due at the middle of the unit
        // after the frame's, as the first frame of a run of its own.
        due = next_clock_unit_middle(pacer.started ? pacer.frame_start_ns : now_ns);
        pacer.run_start_ns = due;
        pacer.frames_in_run = 0;
    } else {
        if (pacer.frames_in_run >= kFramesPerRunLimit) {
            pacer.run_start_ns =
                paced_frame_due(pacer.run_start_ns, pacer.frames_in_run, frames_per_second);
            pacer.frames_in_run = 0;
        }
        ++pacer.frames_in_run;
        due = paced_frame_due(pacer.run_start_ns, pacer.frames_in_run, frames_per_second);
    }
    if (due <= now_ns) {
        pacer.run_start_ns = now_ns;
        pacer.frames_in_run = 0;
        return 0;
    }
    return due - now_ns;
}

uint64_t end_paced_frame(
    FramePacer& pacer, uint64_t now_ns, uint32_t frames_per_second, FrameCadence cadence
) noexcept {
    if (cadence == FrameCadence::restart_after_late || frames_per_second == 0 ||
        frames_per_second == kTicksPerSecond)
        return end_paced_frame(pacer, now_ns, frames_per_second);
    if (frames_per_second != pacer.frames_per_second || !pacer.started) {
        pacer.frames_per_second = frames_per_second;
        pacer.run_start_ns = pacer.started ? pacer.frame_start_ns : now_ns;
        pacer.frames_in_run = 0;
    }
    if (pacer.frames_in_run >= kFramesPerRunLimit) {
        pacer.run_start_ns =
            paced_frame_due(pacer.run_start_ns, pacer.frames_in_run, frames_per_second);
        pacer.frames_in_run = 0;
    }
    ++pacer.frames_in_run;
    const uint64_t due =
        paced_frame_due(pacer.run_start_ns, pacer.frames_in_run, frames_per_second);
    if (due <= now_ns) {
        const uint64_t period = kNanosecondsPerSecond / frames_per_second;
        if (now_ns - due >= period) {
            pacer.run_start_ns = now_ns;
            pacer.frames_in_run = 0;
        }
        return 0;
    }
    return due - now_ns;
}

uint32_t paced_frame_rate(uint32_t max_frames_per_second, const FrameActivity& activity) noexcept {
    if (activity.match_advancing || activity.camera_moving || activity.input_recent ||
        activity.unattended)
        return max_frames_per_second;
    if (max_frames_per_second == 0)
        return kIdleFramesPerSecond;
    return std::min(max_frames_per_second, kIdleFramesPerSecond);
}

uint32_t vsync_frame_cap(float display_hz) noexcept {
    // Not a number, 0 and below: the display reports no rate.
    if (!(display_hz > 0.0F))
        return 0;
    // A whole number of hertz has the next number down below it; any other
    // rate the whole number at or under it.
    const float bounded = std::min(display_hz, static_cast<float>(kHighestVsyncCap + 1));
    const auto below = static_cast<uint32_t>(std::ceil(bounded)) - 1U;
    return std::max(below, kTicksPerSecond);
}

uint32_t vsync_frame_cap(float display_hz, FrameCadence cadence) noexcept {
    if (cadence == FrameCadence::restart_after_late)
        return vsync_frame_cap(display_hz);
    if (!(display_hz > 0.0F))
        return 0;
    const float bounded = std::min(display_hz, static_cast<float>(kHighestVsyncCap));
    return std::max(static_cast<uint32_t>(std::ceil(bounded)), kTicksPerSecond);
}

uint32_t capped_frame_rate(uint32_t frames_per_second, uint32_t cap) noexcept {
    if (cap == 0)
        return frames_per_second;
    if (frames_per_second == 0)
        return cap;
    return std::min(frames_per_second, cap);
}

float next_presentation_alpha(
    TickPresentation& presentation,
    const oa::base::game_loop::Timing& timing,
    const FrameTicks& ticks,
    uint64_t now_ns
) noexcept {
    if (ticks.whole) {
        presentation = {};
        return presentation.alpha;
    }
    // The most ticks one batch runs at the clock's speed: one a unit at
    // normal speed and below, the speed's whole multiple above it.
    const uint32_t batch_limit = std::max<uint32_t>(
        1, (static_cast<uint32_t>(timing.actual_rate) + normal_game_speed - 1) / normal_game_speed
    );
    const bool batch = ticks.ran != 0;
    if (batch)
        presentation.hold =
            ticks.ran < static_cast<uint32_t>(std::max(ticks.owed, 0)) || ticks.ran > batch_limit;
    else if (ticks.owed > 0)
        presentation.hold = true;
    if (presentation.hold) {
        presentation.alpha = 1.0F;
        return presentation.alpha;
    }
    // The clock units since the clock last stepped and the fraction of the
    // current one, read as scaled_clock reads the milliseconds (the product
    // wraps at 32 bits), with the time within the millisecond added.
    const auto now_ms = static_cast<uint32_t>(now_ns / kNanosecondsPerMillisecond);
    const uint32_t scaled = now_ms * kTicksPerSecond;
    const uint32_t whole_units = scaled / kMillisecondsPerSecond;
    const double within_ms = static_cast<double>(now_ns % kNanosecondsPerMillisecond) /
                             static_cast<double>(kNanosecondsPerMillisecond);
    // Drawn one a clock unit, a frame counts the current unit whole: the
    // next frame is due at the next unit.
    const double unit_fraction = ticks.unit_frames
                                     ? 1.0
                                     : (static_cast<double>(scaled % kMillisecondsPerSecond) +
                                        within_ms * static_cast<double>(kTicksPerSecond)) /
                                           static_cast<double>(kMillisecondsPerSecond);
    const uint32_t since = whole_units - timing.previous_clock;
    // A clock read before the step (a reset or a wrap) counts as no time.
    const double units = since > kTicksPerSecond ? 0.0 : static_cast<double>(since) + unit_fraction;
    double alpha = units;
    if (timing.actual_rate < normal_game_speed)
        alpha = static_cast<double>(timing.remainder) +
                units * static_cast<double>(timing.actual_rate) * kSpeedTenths;
    alpha = std::clamp(alpha, 0.0, 1.0);
    if (!batch)
        alpha = std::max(alpha, static_cast<double>(presentation.alpha));
    presentation.alpha = static_cast<float>(alpha);
    return presentation.alpha;
}

double scroll_distance(uint8_t scroll_speed, uint64_t elapsed_ns) noexcept {
    const double units = static_cast<double>(elapsed_ns) * static_cast<double>(kScrollClockHz) /
                         static_cast<double>(kNanosecondsPerSecond);
    const double distance = static_cast<double>(scroll_speed) * units;
    // A frame of a whole clock unit or more scrolls at most kMaxScrollStep,
    // as each 3.1c frame does; a shorter frame at most its share of it.
    const double cap = static_cast<double>(kMaxScrollStep) * std::min(units, 1.0);
    return std::min(distance, cap);
}

void note_frame_measure(
    FrameStatsWindow& window, FrameMeasure measure, uint64_t elapsed_ns
) noexcept {
    auto& spread = window.measuring[static_cast<std::size_t>(measure)];
    const TimeSeverity severity = time_severity(elapsed_ns, window.allowance_ns);
    if (spread.count == 0 || elapsed_ns < spread.least_ns) {
        spread.least_ns = elapsed_ns;
        spread.least_severity = severity;
    }
    if (spread.count == 0 || elapsed_ns > spread.most_ns) {
        spread.most_ns = elapsed_ns;
        spread.most_severity = severity;
    }
    spread.total_ns += elapsed_ns;
    spread.allowance_total_ns += window.allowance_ns;
    ++spread.count;
    if (measure == FrameMeasure::frame)
        note_frame_history(window.history, elapsed_ns, severity);
}

bool roll_frame_stats(FrameStatsWindow& window, uint64_t now_ns) noexcept {
    if (!window.started) {
        window.started = true;
        window.measuring_since_ns = now_ns;
        window.measuring = {};
        return false;
    }
    if (now_ns < window.measuring_since_ns + kNanosecondsPerSecond)
        return false;
    window.shown = window.measuring;
    window.shown_span_ns = now_ns - window.measuring_since_ns;
    window.measuring = {};
    window.measuring_since_ns = now_ns;
    return true;
}

void note_frame_history(
    FrameHistory& history, uint64_t elapsed_ns, TimeSeverity severity
) noexcept {
    const uint64_t span = uint64_t{graph_seconds(history)} * kNanosecondsPerSecond;
    const uint64_t start = history.end_ns;
    history.end_ns += elapsed_ns;
    uint64_t first = middles_by(start, span);
    uint64_t past_last = middles_by(history.end_ns, span);
    if (first == past_last) {
        first = graph_column(history.end_ns, span);
        past_last = first + 1;
    }
    // The columns the frame moves the graph on by start empty.
    const uint64_t last = past_last - 1;
    if (last > history.newest_column) {
        const uint64_t entered =
            std::min<uint64_t>(last - history.newest_column, kFrameGraphColumns);
        for (uint64_t back = 0; back < entered; ++back) {
            const auto slot = static_cast<std::size_t>((last - back) % kFrameGraphColumns);
            history.longest_ns[slot] = 0;
            history.severity[slot] = TimeSeverity::none;
        }
        history.newest_column = last;
    }
    if (history.newest_column + 1 > kFrameGraphColumns)
        first = std::max<uint64_t>(first, history.newest_column + 1 - kFrameGraphColumns);
    for (uint64_t column = first; column < past_last; ++column) {
        const auto slot = static_cast<std::size_t>(column % kFrameGraphColumns);
        if (history.severity[slot] != TimeSeverity::none && history.longest_ns[slot] >= elapsed_ns)
            continue;
        history.longest_ns[slot] = elapsed_ns;
        history.severity[slot] = severity;
    }
}

void set_frame_history_seconds(FrameHistory& history, uint32_t seconds) noexcept {
    const uint32_t held = std::clamp<uint32_t>(seconds, 1, kMostFrameGraphSeconds);
    if (held == history.seconds)
        return;
    history = {};
    history.seconds = held;
}

FrameColumn frame_history_column(const FrameHistory& history, std::size_t age) noexcept {
    if (age >= kFrameGraphColumns || age > history.newest_column)
        return {};
    const auto slot = static_cast<std::size_t>((history.newest_column - age) % kFrameGraphColumns);
    if (history.severity[slot] == TimeSeverity::none)
        return {};
    return {history.longest_ns[slot], history.severity[slot]};
}

uint64_t frame_budget_ns(uint32_t frames_per_second) noexcept {
    return frames_per_second == 0 ? kTickBudgetNs : kNanosecondsPerSecond / frames_per_second;
}

uint64_t frame_allowance_ns(uint32_t frames_per_second, FrameWait wait) noexcept {
    return frame_budget_ns(frames_per_second) +
           (wait == FrameWait::idle ? kIdleWaitSlackNs : kFrameBudgetSlackNs);
}

TimeSeverity time_severity(uint64_t elapsed_ns, uint64_t allowance_ns) noexcept {
    if (elapsed_ns <= allowance_ns)
        return TimeSeverity::within_frame;
    return elapsed_ns <= kTickBudgetNs ? TimeSeverity::within_tick : TimeSeverity::over_tick;
}

std::string_view whole_characters(std::string_view text, std::size_t bytes) noexcept {
    if (text.size() <= bytes)
        return text;
    std::size_t length = bytes;
    while (length > 0 &&
           (static_cast<unsigned char>(text[length]) & kUtf8LeadMask) == kUtf8Continuation)
        --length;
    return text.substr(0, length);
}

std::string_view adapter_model(std::string_view adapter) noexcept {
    constexpr std::array<std::string_view, 10> kMakers{
        "AMD",
        "Apple",
        "ARM",
        "ATI",
        "Intel",
        "Intel(R)",
        "Microsoft",
        "NVIDIA",
        "Qualcomm",
        "Qualcomm(R)"
    };
    for (const std::string_view maker : kMakers) {
        if (adapter.size() <= maker.size() + 1 || adapter[maker.size()] != ' ')
            continue;
        if (std::equal(maker.begin(), maker.end(), adapter.begin(), [](char a, char b) {
                return std::tolower(static_cast<unsigned char>(a)) ==
                       std::tolower(static_cast<unsigned char>(b));
            }))
            return adapter.substr(maker.size() + 1);
    }
    return adapter;
}

bool same_adapter(std::string_view first, std::string_view second) noexcept {
    const auto a = adapter_model(first);
    const auto b = adapter_model(second);
    return std::equal(a.begin(), a.end(), b.begin(), b.end(), [](char x, char y) {
        return std::tolower(static_cast<unsigned char>(x)) ==
               std::tolower(static_cast<unsigned char>(y));
    });
}

std::string_view FrameStatsText::view() const noexcept {
    const auto end = std::find(text.begin(), text.end(), '\0');
    return {text.data(), static_cast<std::size_t>(end - text.begin())};
}

void set_display_row(FrameStatsRow& row, const FrameStatsDisplay& display) noexcept {
    row.kind = FrameStatsRowKind::display;
    row.label = {};
    row.note = {};
    if (display.screen == FrameStatsScreen::none) {
        set_text(row.label, "no window");
        return;
    }
    const std::string_view screen = display.screen == FrameStatsScreen::window      ? "window"
                                    : display.screen == FrameStatsScreen::exclusive ? "exclusive"
                                                                                    : "full screen";
    std::snprintf(
        row.label.text.data(),
        row.label.text.size(),
        "%.*s %dx%d",
        static_cast<int>(screen.size()),
        screen.data(),
        static_cast<int>(display.frame_width),
        static_cast<int>(display.frame_height)
    );
    // The note's parts, each left out when it is not known.
    std::array<char, kModeTextBytes> mode{};
    if (display.mode_width > 0 && display.mode_height > 0) {
        const long rate = std::lround(static_cast<double>(display.refresh_rate));
        if (rate > 0)
            std::snprintf(
                mode.data(),
                mode.size(),
                "%dx%d@%ld",
                static_cast<int>(display.mode_width),
                static_cast<int>(display.mode_height),
                rate
            );
        else
            std::snprintf(
                mode.data(),
                mode.size(),
                "%dx%d",
                static_cast<int>(display.mode_width),
                static_cast<int>(display.mode_height)
            );
    }
    std::array<char, kFrameStatsTextBytes> scale{};
    if (display.display_scale > 0.0F)
        write_scale(display.display_scale, scale.data(), scale.size());
    const char* const gap = mode[0] != '\0' && scale[0] != '\0' ? " " : "";
    std::array<char, kNoteTextBytes> note{};
    std::snprintf(note.data(), note.size(), "%s%s%s", mode.data(), gap, scale.data());
    set_text(row.note, note.data());
}

void set_memory_row(FrameStatsRow& row, const FrameStatsMemory& memory) noexcept {
    row.kind = FrameStatsRowKind::memory;
    set_text(row.label, memory.unified ? "unified" : "VRAM");
    row.values = {};
    row.note = {};
    constexpr uint64_t kMegabyte = uint64_t{1} << 20;
    constexpr uint64_t kGigabyte = kMegabyte << 10;
    // Megabytes up to 99999 of them, gigabytes past, so that the note keeps
    // to five digits a figure; what is used stays in megabytes up to 9999
    // of them beside gigabytes available, as on Apple silicon, where the
    // game uses a sliver of what it may.
    constexpr uint64_t kMostMegabytes = 99999;
    constexpr uint64_t kMostBesideGigabytes = 9999;
    constexpr uint64_t kWholePercent = 100;
    constexpr uint64_t kTickPercent = 80;
    constexpr uint64_t kOverTickPercent = 95;
    const auto megabytes = [&](uint64_t bytes) {
        return static_cast<unsigned long long>((bytes + kMegabyte / 2) / kMegabyte);
    };
    const auto gigabytes = [&](uint64_t bytes) {
        return static_cast<unsigned long long>((bytes + kGigabyte / 2) / kGigabyte);
    };
    const bool available_in_gigabytes = megabytes(memory.available) > kMostMegabytes;
    const bool used_in_gigabytes =
        megabytes(memory.used) > (available_in_gigabytes ? kMostBesideGigabytes : kMostMegabytes);
    const unsigned long long used =
        used_in_gigabytes ? gigabytes(memory.used) : megabytes(memory.used);
    const char* const used_unit = used_in_gigabytes ? "GB" : "MB";
    auto& note = row.note.text;
    if (memory.available == 0) {
        std::snprintf(note.data(), note.size(), "%llu %s", used, used_unit);
        return;
    }
    // The available figure's unit is named only where it is another than
    // the used figure's.
    const unsigned long long available =
        available_in_gigabytes ? gigabytes(memory.available) : megabytes(memory.available);
    const char* const available_unit = available_in_gigabytes == used_in_gigabytes ? ""
                                       : available_in_gigabytes                    ? " GB"
                                                                                   : " MB";
    const int written = std::snprintf(
        note.data(), note.size(), "%llu %s of %llu%s", used, used_unit, available, available_unit
    );
    // Figures too wide for the cell read as unknown rather than cut short.
    if (written < 0 || static_cast<std::size_t>(written) >= note.size()) {
        set_text(row.note, "--");
        return;
    }
    // The share used, rounded to the nearest whole percent; past what the
    // system offers it reads above 100.
    const uint64_t percent =
        memory.used >= memory.available
            ? (memory.used / memory.available) * kWholePercent +
                  ((memory.used % memory.available) * kWholePercent + memory.available / 2) /
                      memory.available
            : (memory.used * kWholePercent + memory.available / 2) / memory.available;
    auto& share = row.values[kFrameStatsMeanColumn];
    std::snprintf(
        share.text.data(),
        share.text.size(),
        "%llu%%",
        static_cast<unsigned long long>(std::min<uint64_t>(percent, 999))
    );
    share.severity = percent < kTickPercent       ? TimeSeverity::within_frame
                     : percent < kOverTickPercent ? TimeSeverity::within_tick
                                                  : TimeSeverity::over_tick;
}

FrameStatsTable frame_stats_table(
    const FrameStatsWindow& window,
    const FrameStatsNotes& notes,
    const FrameStatsRenderer& renderer,
    const FrameStatsDisplay& display,
    const FrameStatsGame& game
) noexcept {
    const bool shown = window.shown_span_ns != 0;
    const uint32_t rate = notes.paced_frames_per_second;
    RowPlaces at{};
    FrameStatsTable table = table_rows(shape_of(renderer, notes), at);

    // The game mode, the build's version in square brackets, and the mod
    // with its version.
    auto& mode = table.rows[at.mode];
    if (!game.rules.empty())
        set_text(mode.label, game.rules);
    else if (game.enhanced_revision == 0)
        set_text(mode.label, "Standard 3.1");
    else
        std::snprintf(
            mode.label.text.data(), mode.label.text.size(), "Enhanced R%u", game.enhanced_revision
        );
    if (!game.engine_version.empty()) {
        JoinedLabel version{};
        version.append("[");
        version.append(game.engine_version);
        version.append("]");
        set_text(mode.values[kFrameStatsMostColumn], version.whole());
    }
    JoinedLabel mod{};
    mod.append(game.mod_name);
    if (!game.mod_name.empty() && !game.mod_version.empty()) {
        mod.append(" ");
        mod.append(game.mod_version);
    }
    set_text(mode.note, mod.whole());

    // The graph's span, where the player chose another than the default.
    if (const uint32_t seconds = graph_seconds(window.history);
        seconds != kDefaultFrameGraphSeconds) {
        auto& span = table.rows[at.timings].note.text;
        std::snprintf(span.data(), span.size(), "graph %u s", seconds);
    }

    auto& frames_row = table.rows[at.rate];
    const auto& frames = spread_of(window.shown, FrameMeasure::frame);
    auto& frames_value = frames_row.values[kFrameStatsMeanColumn];
    if (shown) {
        set_number(frames_value, per_second(frames.count, window.shown_span_ns));
        if (frames.count != 0)
            frames_value.severity = time_severity(
                window.shown_span_ns / frames.count, frames.allowance_total_ns / frames.count
            );
    } else {
        set_text(frames_value, kNoMeasure);
    }
    auto& pacing = frames_row.note.text;
    if (rate == 0)
        set_text(frames_row.note, "no limit");
    else if (rate < notes.max_frames_per_second || notes.max_frames_per_second == 0)
        std::snprintf(pacing.data(), pacing.size(), "idle %u", rate);
    else
        std::snprintf(pacing.data(), pacing.size(), "limit %u", rate);

    for (std::size_t measure = 0; measure < kFrameMeasureCount; ++measure) {
        auto& row = table.rows[at.first_measure + measure];
        set_measure_row(row, window.shown[measure], shown);
        if (shown && measure == static_cast<std::size_t>(FrameMeasure::tick))
            std::snprintf(
                row.note.text.data(),
                row.note.text.size(),
                "%llu/s",
                static_cast<unsigned long long>(
                    per_second(window.shown[measure].count, window.shown_span_ns)
                )
            );
    }

    // The units in the game, and the scripts they run.
    auto& units = table.rows[at.units];
    set_number(units.values[kFrameStatsMeanColumn], notes.units);
    if (notes.units_others)
        set_text(units.note, "+ others");
    auto& scripts = table.rows[at.scripts];
    set_number(scripts.values[kFrameStatsMeanColumn], notes.scripted_units);
    std::snprintf(
        scripts.note.text.data(), scripts.note.text.size(), "%u threads", notes.script_threads
    );

    set_renderer_row(table.rows[at.renderer], renderer);
    if (at.memory != kNoRow)
        set_memory_row(table.rows[at.memory], renderer.memory);
    if (at.turned_device != kNoRow)
        set_turned_device_row(table.rows[at.turned_device], renderer);
    if (at.turned_memory != kNoRow)
        set_memory_row(table.rows[at.turned_memory], renderer.turned_memory);
    set_display_row(table.rows[at.display], display);

    // The draw target, and the anti-aliasing it is drawn with.
    auto& target = table.rows[at.target];
    const int written = display.target_width > 0 && display.target_height > 0
                            ? std::snprintf(
                                  target.label.text.data(),
                                  target.label.text.size(),
                                  "target %dx%d",
                                  static_cast<int>(display.target_width),
                                  static_cast<int>(display.target_height)
                              )
                            : -1;
    // A size too wide for the cell reads as unknown rather than cut short.
    if (written < 0 || static_cast<std::size_t>(written) >= target.label.text.size())
        set_text(target.label, "target --");
    if (!renderer.anti_aliasing.empty()) {
        JoinedLabel samples{};
        samples.append(renderer.anti_aliasing);
        samples.append(" AA");
        set_text(target.note, samples.whole());
    }

    auto& drawn = table.rows[at.drawn];
    set_number(drawn.values[kFrameStatsMeanColumn], notes.units_drawn);
    std::snprintf(
        drawn.note.text.data(),
        drawn.note.text.size(),
        "%u between ticks",
        notes.units_between_ticks
    );
    auto& models = table.rows[at.models];
    if (notes.textures_shown) {
        set_number(models.values[kFrameStatsMeanColumn], notes.textures);
        std::snprintf(
            models.note.text.data(), models.note.text.size(), "%u animated", notes.textures_animated
        );
        return table;
    }
    // The units' picture: its megabytes, rounded up so that a picture held
    // never reads 0, then its budget in the note, and "dots" when the last
    // frame drew the units as dots.
    constexpr uint64_t kMegabyte = uint64_t{1} << 20;
    const auto megabytes = [](uint64_t bytes) {
        return static_cast<unsigned long long>((bytes + kMegabyte - 1) / kMegabyte);
    };
    std::snprintf(
        models.values[kFrameStatsMeanColumn].text.data(),
        models.values[kFrameStatsMeanColumn].text.size(),
        "%llu",
        megabytes(notes.model_bytes)
    );
    const char* dots = notes.units_as_dots ? ", dots" : "";
    if (notes.model_budget == 0)
        std::snprintf(models.note.text.data(), models.note.text.size(), "MB%s", dots);
    else
        // Five digits keep the note in its 24 bytes; a budget is far below
        // 99999 MB, and one above it shows as 99999.
        std::snprintf(
            models.note.text.data(),
            models.note.text.size(),
            "MB of %llu%s",
            std::min(megabytes(notes.model_budget), 99999ULL),
            dots
        );
    return table;
}

FrameStatsTable frame_stats_widest_table(const FrameStatsShape& shape) noexcept {
    // Zeros stand for any digit; a font whose digits differ in width may
    // draw a text a pixel or two past the room kept for it.
    constexpr std::string_view kWidestTime = "000.00";
    RowPlaces at{};
    FrameStatsTable table = table_rows(shape, at);
    // Two digits hold any span's seconds.
    static_assert(kMostFrameGraphSeconds < 100);
    set_text(table.rows[at.timings].note, "graph 00 s");
    set_text(table.rows[at.rate].values[kFrameStatsMeanColumn], "0000");
    set_text(table.rows[at.rate].note, "limit 0000");
    for (std::size_t measure = 0; measure < kFrameMeasureCount; ++measure)
        for (auto& value : table.rows[at.first_measure + measure].values)
            set_text(value, kWidestTime);
    set_text(
        table.rows[at.first_measure + static_cast<std::size_t>(FrameMeasure::tick)].note, "000/s"
    );
    set_text(table.rows[at.units].values[kFrameStatsMeanColumn], "00000");
    set_text(table.rows[at.units].note, "+ others");
    set_text(table.rows[at.scripts].values[kFrameStatsMeanColumn], "00000");
    set_text(table.rows[at.scripts].note, "00000 threads");
    for (const std::size_t memory : {at.memory, at.turned_memory}) {
        if (memory == kNoRow)
            continue;
        set_text(table.rows[memory].label, "unified");
        set_text(table.rows[memory].values[kFrameStatsMeanColumn], "100%");
        set_text(table.rows[memory].note, "9999 MB of 999 GB");
    }
    set_text(table.rows[at.drawn].values[kFrameStatsMeanColumn], "0000");
    set_text(table.rows[at.drawn].note, "0000 between ticks");
    set_text(
        table.rows[at.models].values[kFrameStatsMeanColumn], shape.textures ? "00000" : "0000"
    );
    set_text(table.rows[at.models].note, shape.textures ? "0000 animated" : "MB of 0000, dots");
    // The rows that run on stay empty: the panel cuts their texts to its
    // width.
    return table;
}

FrameStatsTable leave_out_detail(const FrameStatsTable& table, std::size_t left_out) noexcept {
    FrameStatsTable kept{};
    kept.shape = table.shape;
    for (std::size_t row = 0; row < table.row_count && row < table.rows.size(); ++row)
        if (detail_shown(table.rows[row].detail, left_out))
            kept.rows[kept.row_count++] = table.rows[row];
    return kept;
}

uint64_t steady_now_ns() noexcept {
    return static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(
                                     std::chrono::steady_clock::now().time_since_epoch()
    )
                                     .count());
}

} // namespace oa::app::frame_pacing
