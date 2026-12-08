// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The frame times a director render writes (director_frame_times.hpp).
#include "oa/app/director_frame_times.hpp"

#include <algorithm>
#include <cinttypes>
#include <cmath>
#include <cstdio>
#include <stdexcept>
#include <system_error>

namespace oa::app {
namespace {

/// Milliseconds in a second.
constexpr double kMillisecondsPerSecond = 1000.0;
/// Room for one value of a line, its separating space included.
constexpr std::size_t kValueBytes = 32;
/// The percentiles the summary gives besides the median.
constexpr double kHighPercentile = 0.95;
constexpr double kHigherPercentile = 0.99;

/// Returns a value as the file writes it: three decimals for milliseconds,
/// else a whole number.
///
/// @param value the value
/// @param milliseconds true for a time
/// @return the text
[[nodiscard]] std::string value_text(double value, bool milliseconds) {
    std::array<char, kValueBytes> text{};
    if (milliseconds)
        std::snprintf(text.data(), text.size(), "%.3f", value);
    else
        std::snprintf(text.data(), text.size(), "%.0f", value);
    return text.data();
}

/// Returns the value at a nearest-rank percentile of sorted values.
///
/// @param sorted the values, in increasing order, at least one
/// @param share the percentile, from 0 to 1
/// @return the value ceil(share * count) from the smallest, counted from 1
[[nodiscard]] double nearest_rank(const std::vector<double>& sorted, double share) {
    const double rank = std::ceil(share * static_cast<double>(sorted.size()));
    const std::size_t at = rank < 1.0 ? 0 : static_cast<std::size_t>(rank) - 1;
    return sorted[std::min(at, sorted.size() - 1)];
}

/// Returns the spread of some values.
///
/// @param values the values, in any order; sorted on return
/// @return their spread; all zero for none
[[nodiscard]] FrameTimeSpread spread_of(std::vector<double>& values) {
    FrameTimeSpread spread;
    if (values.empty())
        return spread;
    std::sort(values.begin(), values.end());
    double total = 0.0;
    for (const double value : values)
        total += value;
    spread.mean = total / static_cast<double>(values.size());
    spread.median = nearest_rank(values, 0.5);
    spread.p95 = nearest_rank(values, kHighPercentile);
    spread.p99 = nearest_rank(values, kHigherPercentile);
    spread.most = values.back();
    return spread;
}

/// Returns a path's UTF-8 text, for the messages.
///
/// @param path the path
/// @return its UTF-8 text
[[nodiscard]] std::string path_text(const std::filesystem::path& path) {
    const auto text = path.u8string();
    return {text.begin(), text.end()};
}

/// Writes text to the file, or throws naming it.
///
/// @param file the file
/// @param path its path, for the message
/// @param text what to write
void write_text(std::ofstream& file, const std::filesystem::path& path, const std::string& text) {
    file << text;
    file.flush();
    if (!file)
        throw std::runtime_error("cannot write the frame times to " + path_text(path));
}

} // namespace

std::string frame_times_header() {
    std::string line = "frame tick ticks";
    for (const FrameTimeColumn& column : frame_time_columns) {
        line += ' ';
        line += column.name;
    }
    line += '\n';
    return line;
}

std::string frame_times_line(const DirectorFrameTime& time) {
    std::string line = std::to_string(time.frame) + ' ' + std::to_string(time.tick) + ' ' +
                       std::to_string(time.ticks);
    for (std::size_t index = 0; index < frame_time_part_count; ++index) {
        line += ' ';
        line += value_text(time.values[index], frame_time_columns[index].milliseconds);
    }
    line += '\n';
    return line;
}

FrameTimesSummary summarise_frame_times(std::span<const DirectorFrameTime> frames) {
    FrameTimesSummary summary;
    summary.frames = frames.size();
    if (frames.empty())
        return summary;
    std::vector<double> values;
    values.reserve(frames.size());
    for (std::size_t column = 0; column < frame_time_part_count; ++column) {
        values.clear();
        for (const DirectorFrameTime& frame : frames)
            values.push_back(frame.values[column]);
        summary.columns[column] = spread_of(values);
    }
    double tick_total = 0.0;
    values.clear();
    for (const DirectorFrameTime& frame : frames) {
        summary.ticks += frame.ticks;
        tick_total += frame[FrameTimePart::sim] + frame[FrameTimePart::capture];
        double draw = 0.0;
        for (const FrameTimePart part : frame_draw_parts)
            draw += frame[part];
        values.push_back(draw);
    }
    const FrameTimeSpread draw = spread_of(values);
    summary.draw_ms = draw.mean;
    summary.draw_p99_ms = draw.p99;
    summary.tick_ms = summary.ticks != 0 ? tick_total / static_cast<double>(summary.ticks) : 0.0;
    // On one thread a frame of draw milliseconds also plays the ticks its
    // own length brings: frame = draw + frame * ticks a millisecond * tick.
    const double ticking = frame_times_ticks_per_second * summary.tick_ms / kMillisecondsPerSecond;
    if (ticking < 1.0) {
        summary.frame_ms = std::max(
            summary.draw_ms / (1.0 - ticking),
            summary.columns[static_cast<std::size_t>(FrameTimePart::gpu)].mean
        );
        summary.frames_per_second =
            summary.frame_ms > 0.0 ? kMillisecondsPerSecond / summary.frame_ms : 0.0;
    }
    return summary;
}

std::string frame_times_summary_text(const FrameTimesSummary& summary) {
    struct Row {
        const char* name{};
        double FrameTimeSpread::* value{};
    };

    constexpr std::array<Row, 5> rows{
        {{"mean", &FrameTimeSpread::mean},
         {"median", &FrameTimeSpread::median},
         {"p95", &FrameTimeSpread::p95},
         {"p99", &FrameTimeSpread::p99},
         {"max", &FrameTimeSpread::most}}
    };
    std::string text;
    for (const Row& row : rows) {
        text += "# ";
        text += row.name;
        for (std::size_t column = 0; column < frame_time_part_count; ++column) {
            text += ' ';
            text += frame_time_columns[column].name;
            text += ' ';
            text += value_text(
                summary.columns[column].*row.value, frame_time_columns[column].milliseconds
            );
        }
        text += '\n';
    }
    std::array<char, 4 * kValueBytes + 128> line{};
    std::snprintf(
        line.data(),
        line.size(),
        "# frames %zu ticks %" PRIu64 " draw_ms %.3f draw_p99_ms %.3f tick_ms %.3f "
        "frame_ms %.3f fps %.2f\n",
        summary.frames,
        summary.ticks,
        summary.draw_ms,
        summary.draw_p99_ms,
        summary.tick_ms,
        summary.frame_ms,
        summary.frames_per_second
    );
    text += line.data();
    return text;
}

DirectorFrameTimesFile::DirectorFrameTimesFile(const std::filesystem::path& path) : path_(path) {
    if (path.has_parent_path()) {
        std::error_code error;
        std::filesystem::create_directories(path.parent_path(), error);
    }
    file_.open(path, std::ios::binary | std::ios::trunc);
    if (!file_)
        throw std::runtime_error("cannot write the frame times to " + path_text(path));
    write_text(file_, path_, frame_times_header());
}

void DirectorFrameTimesFile::add(const DirectorFrameTime& time) {
    frames_.push_back(time);
    write_text(file_, path_, frame_times_line(time));
}

FrameTimesSummary DirectorFrameTimesFile::finish() {
    const FrameTimesSummary summary = summarise_frame_times(frames_);
    write_text(file_, path_, frame_times_summary_text(summary));
    file_.close();
    if (!file_)
        throw std::runtime_error("cannot write the frame times to " + path_text(path_));
    return summary;
}

} // namespace oa::app
