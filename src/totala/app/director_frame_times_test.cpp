// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The frame times a director render writes: the header's columns, a
// frame's line, the summary's spreads, the draw time and the frames a
// second the frames imply on one thread, and the file they are written to.
#include "oa/app/director_frame_times.hpp"

#include "oa/test/check.hpp"

#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

using oa::app::DirectorFrameTime;
using oa::app::FrameTimePart;

/// Tells whether two values lie within a millionth of each other.
///
/// @param a one value
/// @param b the other
/// @return true when they are that close
bool near(double a, double b) {
    return std::abs(a - b) <= 1.0e-6;
}

/// Returns the words of a line.
///
/// @param line the line
/// @return its words, split at spaces
std::vector<std::string> words_of(const std::string& line) {
    std::istringstream stream(line);
    std::vector<std::string> words;
    for (std::string word; stream >> word;)
        words.push_back(word);
    return words;
}

void header_names_every_column() {
    const auto words = words_of(oa::app::frame_times_header());
    OA_CHECK(words.size() == 3 + oa::app::frame_time_part_count);
    OA_CHECK(words[0] == "frame" && words[1] == "tick" && words[2] == "ticks");
    OA_CHECK(words[3] == "sim_ms");
    OA_CHECK(words.back() == "world_reads");
    OA_CHECK(oa::app::frame_times_header().back() == '\n');
}

void line_writes_times_and_counts() {
    DirectorFrameTime time;
    time.frame = 12;
    time.tick = 340;
    time.ticks = 3;
    time[FrameTimePart::sim] = 20.25;
    time[FrameTimePart::gpu] = 1.0 / 3.0;
    time[FrameTimePart::vertices] = 123456;
    time[FrameTimePart::queued_bytes] = 9876543210.0;
    const std::string line = oa::app::frame_times_line(time);
    const auto words = words_of(line);
    OA_CHECK(words.size() == 3 + oa::app::frame_time_part_count);
    OA_CHECK(words[0] == "12" && words[1] == "340" && words[2] == "3");
    OA_CHECK(words[3 + static_cast<size_t>(FrameTimePart::sim)] == "20.250");
    OA_CHECK(words[3 + static_cast<size_t>(FrameTimePart::gpu)] == "0.333");
    OA_CHECK(words[3 + static_cast<size_t>(FrameTimePart::vertices)] == "123456");
    OA_CHECK(words[3 + static_cast<size_t>(FrameTimePart::queued_bytes)] == "9876543210");
    OA_CHECK(line.back() == '\n');
}

void summary_spreads_each_column() {
    std::vector<DirectorFrameTime> frames(100);
    for (size_t index = 0; index < frames.size(); ++index) {
        frames[index].frame = index;
        frames[index][FrameTimePart::stage] = static_cast<double>(index + 1);
    }
    const auto summary = oa::app::summarise_frame_times(frames);
    const auto& stage = summary.columns[static_cast<size_t>(FrameTimePart::stage)];
    OA_CHECK(summary.frames == 100);
    OA_CHECK(near(stage.mean, 50.5));
    OA_CHECK(near(stage.median, 50.0));
    OA_CHECK(near(stage.p95, 95.0));
    OA_CHECK(near(stage.p99, 99.0));
    OA_CHECK(near(stage.most, 100.0));
    OA_CHECK(near(summary.draw_ms, 50.5));
    OA_CHECK(near(summary.draw_p99_ms, 99.0));
}

void summary_implies_one_thread_frames() {
    // Two frames of 60 ms of drawing, three ticks each of 5 ms: a frame of
    // F ms plays 30 F / 1000 ticks, so F = 60 / (1 - 0.15).
    std::vector<DirectorFrameTime> frames(2);
    for (auto& frame : frames) {
        frame.ticks = 3;
        frame[FrameTimePart::sim] = 12.0;
        frame[FrameTimePart::capture] = 3.0;
        frame[FrameTimePart::plan] = 20.0;
        frame[FrameTimePart::stage] = 30.0;
        frame[FrameTimePart::execute] = 10.0;
        // The card's wait, the read-back and the output are not drawing.
        frame[FrameTimePart::gpu] = 4.0;
        frame[FrameTimePart::readback] = 7.0;
        frame[FrameTimePart::output] = 2.0;
        // Nor are the counts.
        frame[FrameTimePart::vertices] = 1000000;
    }
    auto summary = oa::app::summarise_frame_times(frames);
    OA_CHECK(summary.ticks == 6);
    OA_CHECK(near(summary.draw_ms, 60.0));
    OA_CHECK(near(summary.tick_ms, 5.0));
    OA_CHECK(near(summary.frame_ms, 60.0 / 0.85));
    OA_CHECK(near(summary.frames_per_second, 1000.0 / (60.0 / 0.85)));

    // A card that takes longer than the processor sets the pace.
    for (auto& frame : frames)
        frame[FrameTimePart::gpu] = 100.0;
    summary = oa::app::summarise_frame_times(frames);
    OA_CHECK(near(summary.frame_ms, 100.0));
    OA_CHECK(near(summary.frames_per_second, 10.0));

    // Ticks that take every millisecond of a second leave no frame rate.
    for (auto& frame : frames)
        frame[FrameTimePart::sim] = 120.0;
    summary = oa::app::summarise_frame_times(frames);
    OA_CHECK(summary.frame_ms == 0.0 && summary.frames_per_second == 0.0);

    OA_CHECK(oa::app::summarise_frame_times({}).frames == 0);
}

void summary_text_starts_each_line_with_a_mark() {
    std::vector<DirectorFrameTime> frames(1);
    frames[0][FrameTimePart::plan] = 2.0;
    const std::string text =
        oa::app::frame_times_summary_text(oa::app::summarise_frame_times(frames));
    std::istringstream lines(text);
    int count = 0;
    for (std::string line; std::getline(lines, line); ++count)
        OA_CHECK(line.rfind("# ", 0) == 0);
    OA_CHECK(count == 6);
    OA_CHECK(text.find("# mean sim_ms 0.000 capture_ms 0.000 plan_ms 2.000") == 0);
    OA_CHECK(text.find("# frames 1 ticks 0 draw_ms 2.000") != std::string::npos);
    OA_CHECK(text.find(" fps 500.00\n") != std::string::npos);
}

void file_holds_header_lines_and_summary() {
    const auto directory =
        std::filesystem::temp_directory_path() / "oa-director-frame-times-test" / "nested";
    std::filesystem::remove_all(directory.parent_path());
    const auto path = directory / "times.txt";
    {
        oa::app::DirectorFrameTimesFile file(path);
        DirectorFrameTime time;
        time[FrameTimePart::plan] = 4.0;
        file.add(time);
        time.frame = 1;
        time[FrameTimePart::plan] = 6.0;
        file.add(time);
        const auto summary = file.finish();
        OA_CHECK(summary.frames == 2 && near(summary.draw_ms, 5.0));
    }
    // Read and closed before the folder is removed: Windows will not remove a
    // file that is still open.
    std::string text;
    {
        std::ifstream in(path);
        text.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    }
    OA_CHECK(text.rfind(oa::app::frame_times_header(), 0) == 0);
    OA_CHECK(text.find("\n0 0 0 0.000 0.000 4.000 ") != std::string::npos);
    OA_CHECK(text.find("\n1 0 0 0.000 0.000 6.000 ") != std::string::npos);
    OA_CHECK(text.find("\n# frames 2 ") != std::string::npos);
    std::filesystem::remove_all(directory.parent_path());

    bool refused = false;
    try {
        oa::app::DirectorFrameTimesFile file(std::filesystem::path{});
    } catch (const std::runtime_error& error) {
        refused = std::string(error.what()).find("cannot write the frame times") == 0;
    }
    OA_CHECK(refused);
}

} // namespace

int main() {
    header_names_every_column();
    line_writes_times_and_counts();
    summary_spreads_each_column();
    summary_implies_one_thread_frames();
    summary_text_starts_each_line_with_a_mark();
    file_holds_header_lines_and_summary();
    return oa::test::check_exit_status();
}
