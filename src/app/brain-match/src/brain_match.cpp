// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The seats a brain match names, the tick it ends on, and the lines it prints.
#include "oa/app/brain_match.hpp"

#include "oa/formats/oabrain/manifest.hpp"
#include "oa/sim/brains/shadow.hpp"

#include <charconv>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <iomanip>
#include <ios>
#include <limits>
#include <sstream>
#include <string>
#include <string_view>
#include <system_error>

namespace oa::app {
namespace {

const char* shadow_start_word(oa::sim::brains::ShadowStart start) {
    if (start == oa::sim::brains::ShadowStart::same)
        return "same";
    if (start == oa::sim::brains::ShadowStart::differs)
        return "differs";
    return "not compared";
}

void write_shadow_text(const std::filesystem::path& path, const char* text) {
    std::ofstream out(path, std::ios::binary);
    if (out && text != nullptr)
        out << text;
}

enum class PairSplit { two, one, many, empty };

/// Splits text at one comma into two non-empty parts. Nothing is trimmed.
PairSplit split_pair(std::string_view text, std::string_view& first, std::string_view& second) {
    const std::size_t comma = text.find(',');
    if (comma == std::string_view::npos)
        return PairSplit::one;
    if (text.find(',', comma + 1) != std::string_view::npos)
        return PairSplit::many;
    first = text.substr(0, comma);
    second = text.substr(comma + 1);
    if (first.empty() || second.empty())
        return PairSplit::empty;
    return PairSplit::two;
}

/// The largest side number a seat's side record holds.
constexpr uint32_t most_side_number = 255;

[[nodiscard]] bool builtin_level(std::string_view level) noexcept {
    return level == "easy" || level == "medium" || level == "hard";
}

} // namespace

const char* end_word(BrainMatchEnd reason) noexcept {
    if (reason == BrainMatchEnd::last_standing)
        return "last-standing";
    if (reason == BrainMatchEnd::draw)
        return "draw";
    return "time";
}

bool brain_match_builtin(std::string_view spec) noexcept {
    return spec == "builtin";
}

bool brain_match_folder(std::string_view spec) noexcept {
    if (spec.empty())
        return false;
    if (spec.front() == '.')
        return true;
    return spec.find('/') != std::string_view::npos || spec.find('\\') != std::string_view::npos;
}

std::optional<std::array<BrainMatchSeat, 2>>
parse_brain_match(std::string_view seats, std::string_view levels, std::string& error) {
    std::string_view first;
    std::string_view second;
    const PairSplit seats_split = split_pair(seats, first, second);
    if (seats_split == PairSplit::empty) {
        error = "--brain-match has an empty seat";
        return std::nullopt;
    }
    if (seats_split != PairSplit::two) {
        error = "--brain-match expects two seats";
        return std::nullopt;
    }

    std::string_view level_first;
    std::string_view level_second;
    if (!levels.empty()) {
        const PairSplit levels_split = split_pair(levels, level_first, level_second);
        if (levels_split == PairSplit::empty) {
            error = "--brain-levels has an empty level";
            return std::nullopt;
        }
        if (levels_split != PairSplit::two) {
            error = "--brain-levels expects two levels";
            return std::nullopt;
        }
    }

    std::array<BrainMatchSeat, 2> parsed;
    const std::string_view specs[2] = {first, second};
    const std::string_view level_text[2] = {level_first, level_second};
    for (std::size_t index = 0; index < 2; ++index) {
        parsed[index].spec = std::string(specs[index]);
        parsed[index].level = std::string(level_text[index]);
        if (brain_match_builtin(specs[index])) {
            if (!parsed[index].level.empty() && !builtin_level(parsed[index].level)) {
                error = "--brain-levels: a built-in level is easy, medium or hard";
                return std::nullopt;
            }
            continue;
        }
        if (brain_match_folder(specs[index]))
            continue;
        if (!oa::formats::oabrain::brain_id(specs[index])) {
            error = "--brain-match: " + parsed[index].spec + " is not a brain id";
            return std::nullopt;
        }
    }
    error.clear();
    return parsed;
}

std::optional<std::array<int32_t, 2>>
parse_brain_sides(std::string_view sides, std::string& error) {
    if (sides.empty()) {
        error.clear();
        return std::array<int32_t, 2>{0, 1};
    }
    std::string_view first;
    std::string_view second;
    const PairSplit split = split_pair(sides, first, second);
    if (split == PairSplit::empty) {
        error = "--brain-sides has an empty side";
        return std::nullopt;
    }
    if (split != PairSplit::two) {
        error = "--brain-sides expects two sides";
        return std::nullopt;
    }
    std::array<int32_t, 2> parsed{};
    const std::string_view parts[2] = {first, second};
    for (std::size_t index = 0; index < 2; ++index) {
        const std::string_view part = parts[index];
        uint32_t value = 0;
        const char* const last = part.data() + part.size();
        const auto read = std::from_chars(part.data(), last, value);
        if (part.front() < '0' || part.front() > '9' || read.ec != std::errc{} ||
            read.ptr != last || value > most_side_number) {
            error = "--brain-sides: a side is a whole number from 0 through " +
                    std::to_string(most_side_number);
            return std::nullopt;
        }
        parsed[index] = static_cast<int32_t>(value);
    }
    error.clear();
    return parsed;
}

BrainMatchEnd brain_match_end(
    std::span<const uint32_t, 2> live_units, uint32_t tick, uint32_t ticks, uint8_t& winner
) noexcept {
    const bool left = live_units[0] > 0;
    const bool right = live_units[1] > 0;
    if (left != right) {
        winner = left ? static_cast<uint8_t>(0) : static_cast<uint8_t>(1);
        return BrainMatchEnd::last_standing;
    }
    if (!left) {
        winner = 255;
        return BrainMatchEnd::draw;
    }
    if (tick >= ticks) {
        winner = 255;
        return BrainMatchEnd::time;
    }
    return BrainMatchEnd::going;
}

int64_t brain_match_whole(double value) noexcept {
    if (!std::isfinite(value))
        return 0;
    const double whole = std::trunc(value);
    constexpr double greatest = static_cast<double>(std::numeric_limits<int64_t>::max());
    constexpr double least = static_cast<double>(std::numeric_limits<int64_t>::min());
    if (whole >= greatest)
        return std::numeric_limits<int64_t>::max();
    if (whole <= least)
        return std::numeric_limits<int64_t>::min();
    return static_cast<int64_t>(whole);
}

void write_brain_match_heading(
    std::ostream& out, std::string_view map, uint32_t seed, uint64_t ticks
) {
    out << "brain match: map " << map << " seed " << seed << " ticks " << ticks << '\n';
}

void write_brain_match_brain(
    std::ostream& out,
    int seat,
    std::string_view id,
    std::string_view version,
    std::string_view level,
    int side
) {
    out << "brain match: seat " << seat << ' ' << id << ' ' << version << " level " << level
        << " side " << side << '\n';
}

void write_brain_match_builtin(std::ostream& out, int seat, std::string_view level, int side) {
    out << "brain match: seat " << seat << " built-in level " << level << " side " << side << '\n';
}

void write_brain_match_end(std::ostream& out, uint32_t tick, uint8_t winner, BrainMatchEnd reason) {
    const char* who = "none";
    if (winner == 0)
        who = "seat 1";
    else if (winner == 1)
        who = "seat 2";
    out << "brain match: end tick " << tick << " winner " << who << " reason " << end_word(reason)
        << '\n';
}

void write_brain_match_totals(
    std::ostream& out,
    int seat,
    int64_t units,
    int64_t built,
    int64_t lost,
    int64_t kills,
    int64_t metal,
    int64_t energy,
    int64_t metal_produced,
    int64_t energy_produced,
    bool has_instructions,
    uint64_t instructions,
    std::string_view status
) {
    out << "brain match: seat " << seat << " units " << units << " built " << built << " lost "
        << lost << " kills " << kills << " metal " << metal << " energy " << energy
        << " metal-produced " << metal_produced << " energy-produced " << energy_produced
        << " instructions ";
    if (has_instructions)
        out << instructions;
    else
        out << '-';
    out << " status " << status << '\n';
}

void write_brain_match_stopped(std::ostream& out, int seat, std::string_view reason) {
    out << "brain match: seat " << seat << " stopped: " << reason << '\n';
}

void write_brain_match_unseated(
    std::ostream& out, int seat, std::string_view id, std::string_view reason
) {
    out << "brain match: seat " << seat << ' ' << id << " was not seated: " << reason << '\n';
}

void write_brain_match_unplayable(std::ostream& out, std::string_view map) {
    out << "brain match: map " << map << " could not be played\n";
}

void write_brain_match_side_lacked(std::ostream& out, int seat, int32_t side, uint32_t count) {
    out << "brain match: seat " << seat << ": side " << side << " is not one of this game's "
        << count << " sides\n";
}

void write_brain_match_digest(std::ostream& out, uint64_t digest) {
    std::ostringstream text;
    text << std::hex << std::nouppercase << std::setw(16) << std::setfill('0') << digest;
    out << "brain match: digest " << text.str() << '\n';
}

std::string folder_id(std::string_view spec) {
    std::size_t start = 0;
    for (std::size_t index = 0; index < spec.size(); ++index) {
        if (spec[index] == '/' || spec[index] == '\\')
            start = index + 1;
    }
    if (start >= spec.size())
        return {};
    return std::string(spec.substr(start));
}

/// The id the report may print. A folder contributes its last piece, never
/// the path.
std::string seat_name(std::string_view recorded, std::string_view spec) {
    if (!recorded.empty())
        return std::string(recorded);
    if (brain_match_folder(spec)) {
        const std::string id = folder_id(spec);
        if (!id.empty())
            return id;
        return "brain";
    }
    if (!spec.empty())
        return std::string(spec);
    return "brain";
}

void write_brain_shadow_report(
    std::ostream& out,
    int seat,
    const oa::sim::brains::ShadowReport& report,
    const std::filesystem::path& directory
) {
    out << "brain shadow: seat " << seat << ": ";
    if (report.stopped) {
        out << "stopped at tick " << report.stopped_tick << ": "
            << (report.message != nullptr ? report.message : "") << '\n';
    } else {
        out << "start " << shadow_start_word(report.start) << ", " << report.ticks << " ticks, ";
        if (report.differ_count == 0)
            out << "no difference\n";
        else
            out << "first difference at tick " << report.first_tick << " in " << report.section
                << ", " << report.differ_count << " ticks differ\n";
    }
    if (const auto& costs = report.costs; costs.turns != 0) {
        constexpr uint32_t microseconds_per_millisecond = 1000;
        out << "brain shadow: seat " << seat << ": most instructions " << costs.most_instructions
            << " at tick " << costs.most_tick << ", lowest bank " << costs.lowest_bank << " of "
            << costs.bank_limit << ", longest turn "
            << costs.longest_microseconds / microseconds_per_millisecond << " ms\n";
    }
    if (directory.empty())
        return;
    std::error_code error;
    std::filesystem::create_directories(directory, error);
    if (error)
        return;
    const std::string prefix = "seat-" + std::to_string(seat);
    write_shadow_text(directory / (prefix + "-start-builtin.log"), report.start_builtin);
    write_shadow_text(directory / (prefix + "-start-brain.log"), report.start_brain);
    for (uint8_t index = 0; index < report.tick_files; ++index) {
        const std::string tick = prefix + "-tick-" + std::to_string(report.tick_numbers[index]);
        write_shadow_text(directory / (tick + "-builtin.log"), report.tick_builtin[index]);
        write_shadow_text(directory / (tick + "-brain.log"), report.tick_brain[index]);
    }
}

void write_brain_match_report(std::ostream& out, const BrainMatchReport& report) {
    write_brain_match_heading(out, report.map, report.seed, report.ticks);
    int seat = 0;
    for (const auto& row : report.rows) {
        ++seat;
        if (row.builtin)
            write_brain_match_builtin(out, seat, row.level.empty() ? "hard" : row.level, row.side);
        else
            write_brain_match_brain(out, seat, row.id, row.version, row.level, row.side);
    }
    write_brain_match_end(out, report.tick, report.winner, report.reason);
    seat = 0;
    for (const auto& row : report.rows) {
        ++seat;
        std::string status = "playing";
        if (row.builtin)
            status = "built-in";
        else if (row.stopped_tick)
            status = "stopped-at " + std::to_string(*row.stopped_tick);
        write_brain_match_totals(
            out,
            seat,
            row.units,
            row.built,
            row.lost,
            row.kills,
            row.metal,
            row.energy,
            row.metal_produced,
            row.energy_produced,
            !row.builtin,
            row.instructions,
            status
        );
        if (!row.builtin && row.stopped_tick)
            write_brain_match_stopped(out, seat, row.stop_reason);
    }
    write_brain_match_digest(out, report.digest);
}

} // namespace oa::app
