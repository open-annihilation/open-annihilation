// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The frame times a director render writes with --frame-times FILE
// (docs/director.md): how long each drawn frame took, part by part, with
// no window and on the render's own fixed clock, so that two builds draw
// the same frames from the same ticks and their times compare part by
// part.
//
// The file holds a header line naming the columns, then one line a drawn
// frame: its number, the tick it shows, the ticks played since the frame
// before, and each column's value; the times are milliseconds of wall
// time, the rest are counts and bytes. After the last frame, lines that
// begin with `#` give each column's mean, median, 95th and 99th
// percentile and largest value, and the frames a second the frames imply
// on one thread at 30 ticks a second.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace oa::app {

/// A part of a drawn frame the times measure, or a count of its work. The
/// order is the order of the file's columns.
enum class FrameTimePart : uint8_t {
    /// The match's ticks played for the frame: the simulation alone.
    sim,
    /// What the presentation notes after each of those ticks: the units'
    /// poses for the frames between ticks, their shots and debris, the
    /// units of players this machine does not simulate, and the effects.
    capture,
    /// The frame's draw list: the planner, which poses each unit's model on
    /// the drawing threads and lays out what the battlefield shows, the
    /// HUD, the fog and what the painters paint over the battlefield.
    plan,
    /// The HUD's and the painters' layers uploaded to the card.
    upload,
    /// The card's frame laid out: the terrain's and the fog's quads.
    build,
    /// The Full tier's model and sprite stages: every unit's, feature's
    /// and projectile's triangles, and their pages' texels uploaded.
    stage,
    /// The card's frame handed to SDL's renderer, which queues each draw.
    execute,
    /// The world effects over the card's picture: lights and heat.
    effects,
    /// The rest of the Full tier's frame but its present: the zoomed-out
    /// picture moved onto the frame, the painters' layer and the HUD drawn
    /// over it.
    finish,
    /// The frame's present, with what is laid over the card's picture then:
    /// SDL's renderer turning its queue into the card's commands, copying
    /// the queued vertices up and, with no window, submitting the commands.
    flush,
    /// The card waited for: what it has left to draw once the processor has
    /// submitted the frame.
    gpu,
    /// The frame's pixels read back from the card and converted, which a
    /// player's frame does not do.
    readback,
    /// The frame handed to the render's output: its hash and the encoder.
    output,
    /// Vertices of the card's frame.
    vertices,
    /// Indices of the card's frame.
    indices,
    /// Batches of the card's frame.
    batches,
    /// Geometry calls the frame made to SDL's renderer.
    calls,
    /// Vertices SDL's renderer queued for those calls, one an index.
    queued_vertices,
    /// Bytes of those vertices as SDL's renderers queue them: a position, a
    /// colour and, from a page, a texture coordinate, each in floats.
    queued_bytes,
    /// Bytes written to the card's pages and layers in the frame.
    uploaded_bytes,
    /// Units the frame's draw list drew.
    units,
    /// Polygons of models the model stage emitted as triangles.
    polygons,
    /// Models whose triangles the frame took from the frame before.
    bodies_kept,
    /// Drawing orders worked out for models in poses none was kept for.
    orders_found,
    /// Times the world's pixels were read back to be worked on by the
    /// processor: none where a graphics card draws the frame, unless a
    /// graphics pack filters its picture.
    world_reads,
    count
};

/// The parts and counts a frame's line holds.
inline constexpr std::size_t frame_time_part_count = static_cast<std::size_t>(FrameTimePart::count);

/// A column of the file: its name and whether it holds milliseconds.
struct FrameTimeColumn {
    std::string_view name{};
    bool milliseconds{};
};

/// Each column, by FrameTimePart. The names stay the same from one release
/// to the next, so that renders of different builds compare.
inline constexpr std::array<FrameTimeColumn, frame_time_part_count> frame_time_columns{
    {{"sim_ms", true},        {"capture_ms", true},      {"plan_ms", true},
     {"upload_ms", true},     {"build_ms", true},        {"stage_ms", true},
     {"execute_ms", true},    {"effects_ms", true},      {"finish_ms", true},
     {"flush_ms", true},      {"gpu_ms", true},          {"readback_ms", true},
     {"output_ms", true},     {"vertices", false},       {"indices", false},
     {"batches", false},      {"calls", false},          {"queued_vertices", false},
     {"queued_bytes", false}, {"uploaded_bytes", false}, {"units", false},
     {"polygons", false},     {"bodies_kept", false},    {"orders_found", false},
     {"world_reads", false}}
};

/// The parts whose times make up the processor's work of drawing a frame,
/// the frame's ticks left out: from the draw list to the flush, the card's
/// wait, the read-back and the output left out.
inline constexpr std::array<FrameTimePart, 8> frame_draw_parts{
    FrameTimePart::plan,
    FrameTimePart::upload,
    FrameTimePart::build,
    FrameTimePart::stage,
    FrameTimePart::execute,
    FrameTimePart::effects,
    FrameTimePart::finish,
    FrameTimePart::flush
};

/// Ticks a second the implied frame rate is worked out at: the game's rate.
inline constexpr double frame_times_ticks_per_second = 30.0;

/// Bytes SDL's renderers queue for one vertex drawn without a page: a
/// position and a colour, six floats.
inline constexpr uint64_t queued_plain_vertex_bytes = 6 * sizeof(float);
/// Bytes they queue for one drawn from a page: eight floats, a texture
/// coordinate added.
inline constexpr uint64_t queued_paged_vertex_bytes = 8 * sizeof(float);

/// One drawn frame's times and counts.
struct DirectorFrameTime {
    uint64_t frame{}; ///< the video's frame, counted from 0
    uint32_t tick{};  ///< the tick it shows
    uint32_t ticks{}; ///< ticks played since the frame drawn before
    /// Each part's milliseconds or count, by FrameTimePart.
    std::array<double, frame_time_part_count> values{};

    /// Returns a part's value.
    ///
    /// @param part the part
    /// @return its milliseconds or count
    [[nodiscard]] double& operator[](FrameTimePart part) noexcept {
        return values[static_cast<std::size_t>(part)];
    }

    /// Returns a part's value.
    ///
    /// @param part the part
    /// @return its milliseconds or count
    [[nodiscard]] double operator[](FrameTimePart part) const noexcept {
        return values[static_cast<std::size_t>(part)];
    }
};

/// One column's spread over a render's frames.
struct FrameTimeSpread {
    double mean{};
    double median{};
    double p95{}; ///< the 95th percentile, nearest rank
    double p99{}; ///< the 99th percentile, nearest rank
    double most{};
};

/// What a render's frames add up to.
struct FrameTimesSummary {
    std::size_t frames{};
    uint64_t ticks{}; ///< ticks played for the frames, the first frame's included
    /// Each column's spread, by FrameTimePart.
    std::array<FrameTimeSpread, frame_time_part_count> columns{};
    /// The processor's milliseconds a frame spends drawing (frame_draw_parts),
    /// the read-back and output left out: their mean.
    double draw_ms{};
    /// The same at the 99th percentile of the frames' sums.
    double draw_p99_ms{};
    /// Milliseconds a tick takes, the simulation and the notes after it
    /// together: sim and capture over the ticks played.
    double tick_ms{};
    /// Milliseconds a frame takes on one thread that ticks and draws, at
    /// 30 ticks a second: draw_ms / (1 - 30 * tick_ms / 1000), or the
    /// card's mean wait where that is longer; 0 where the ticks alone take
    /// a second or more of every second.
    double frame_ms{};
    /// The frames a second frame_ms implies; 0 where it is 0.
    double frames_per_second{};
};

/// Returns the file's header line, the column names after frame, tick and
/// ticks, separated by spaces, with its line end.
///
/// @return the line
[[nodiscard]] std::string frame_times_header();

/// Returns a frame's line, with its line end: milliseconds with three
/// decimals, counts as whole numbers.
///
/// @param time the frame's times
/// @return the line
[[nodiscard]] std::string frame_times_line(const DirectorFrameTime& time);

/// Works out what a render's frames add up to.
///
/// @param frames the frames, in order
/// @return the summary; all zero for no frames
[[nodiscard]] FrameTimesSummary summarise_frame_times(std::span<const DirectorFrameTime> frames);

/// Returns the summary's lines, each beginning with `#`, with their line
/// ends: one for each spread of every column, then the draw, tick and frame
/// times and the frames a second.
///
/// @param summary the summary
/// @return the lines
[[nodiscard]] std::string frame_times_summary_text(const FrameTimesSummary& summary);

/// The file --frame-times writes, filled as the render draws.
class DirectorFrameTimesFile {
  public:

    /// Makes the file, its directory too when missing, and writes its
    /// header. Throws std::runtime_error naming the file when it cannot be
    /// written.
    ///
    /// @param path the file
    explicit DirectorFrameTimesFile(const std::filesystem::path& path);

    /// Writes a frame's line. Throws std::runtime_error when the line
    /// cannot be written.
    ///
    /// @param time the frame's times
    void add(const DirectorFrameTime& time);

    /// Writes the summary and closes the file. Throws std::runtime_error
    /// when it cannot be written.
    ///
    /// @return the summary
    FrameTimesSummary finish();

  private:

    std::filesystem::path path_{};
    std::ofstream file_{};
    std::vector<DirectorFrameTime> frames_{};
};

} // namespace oa::app
