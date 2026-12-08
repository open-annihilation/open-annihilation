// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A Brain Lab setup: its seats, its file, when its match ends, and the lines
// a headless one prints; a windowed match's streams (its console lines,
// samples, timeline and marks) and its panels' layout.

#include "oa/app/brain_lab.hpp"
#include "oa/app/brain_lab_panels.hpp"
#include "oa/app/brain_lab_streams.hpp"

#include "oa/test/check.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <exception>
#include <optional>
#include <span>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

namespace lab = oa::app;

std::optional<lab::BrainLabSetup>
read(std::string_view text, std::string& error, std::string_view folder = {}) {
    const auto* bytes = reinterpret_cast<const uint8_t*>(text.data());
    return lab::read_brain_lab_setup(std::span<const uint8_t>(bytes, text.size()), folder, error);
}

void expect_refused(std::string_view text, std::string_view words) {
    std::string error;
    const auto setup = read(text, error);
    OA_CHECK(!setup.has_value());
    OA_CHECK(error.find(words) != std::string::npos);
    if (error.find(words) == std::string::npos)
        std::fprintf(stderr, "error was: %s\n", error.c_str());
}

void the_first_setup_is_two_built_in_players() {
    const lab::BrainLabSetup setup = lab::brain_lab_first_setup("Ashap Plateau");
    OA_CHECK(setup.map == "Ashap Plateau");
    OA_CHECK(setup.seats.size() == 2);
    OA_CHECK(setup.seats[0].brain == "builtin");
    OA_CHECK(setup.seats[0].side == 0);
    OA_CHECK(setup.seats[1].side == 1);
    OA_CHECK(setup.seats[0].team == lab::brain_lab_no_team);
    OA_CHECK(!setup.seed.has_value());
    OA_CHECK(setup.time_limit == 0);
    OA_CHECK(setup.end == lab::BrainLabEndRule::last_standing);
    std::string error;
    OA_CHECK(lab::check_brain_lab_setup(setup, error));
    OA_CHECK(error.empty());
}

void the_seat_count_stays_between_two_and_ten() {
    lab::BrainLabSetup setup = lab::brain_lab_first_setup("Ashap Plateau");
    setup.seats[0].brain = "steady-commander";
    lab::brain_lab_set_seat_count(setup, 10);
    OA_CHECK(setup.seats.size() == 10);
    // Added seats alternate sides, player 1 first, and keep earlier seats.
    OA_CHECK(setup.seats[0].brain == "steady-commander");
    for (std::size_t index = 0; index < setup.seats.size(); ++index)
        OA_CHECK(setup.seats[index].side == static_cast<int32_t>(index % 2));
    lab::brain_lab_set_seat_count(setup, 11);
    OA_CHECK(setup.seats.size() == 10);
    lab::brain_lab_set_seat_count(setup, 3);
    OA_CHECK(setup.seats.size() == 3);
    OA_CHECK(setup.seats[0].brain == "steady-commander");
    lab::brain_lab_set_seat_count(setup, 1);
    OA_CHECK(setup.seats.size() == 2);
    lab::brain_lab_set_seat_count(setup, 0);
    OA_CHECK(setup.seats.size() == 2);
}

void a_setup_is_checked() {
    std::string error;
    lab::BrainLabSetup setup = lab::brain_lab_first_setup("Ashap Plateau");
    setup.map.clear();
    OA_CHECK(!lab::check_brain_lab_setup(setup, error));
    OA_CHECK(error == "a Brain Lab match names its map");

    setup = lab::brain_lab_first_setup("Ashap Plateau");
    setup.seats.pop_back();
    OA_CHECK(!lab::check_brain_lab_setup(setup, error));
    OA_CHECK(error == "a Brain Lab match has 2 to 10 seats");
    setup.seats.resize(11);
    OA_CHECK(!lab::check_brain_lab_setup(setup, error));

    setup = lab::brain_lab_first_setup("Ashap Plateau");
    setup.seats[1].level = "nightmare";
    OA_CHECK(!lab::check_brain_lab_setup(setup, error));
    OA_CHECK(error == "seat 2: a built-in level is easy, medium or hard");
    for (const char* level : {"easy", "medium", "hard", ""}) {
        setup.seats[1].level = level;
        OA_CHECK(lab::check_brain_lab_setup(setup, error));
    }
    setup.seats[1].options.emplace_back("aggression", "high");
    OA_CHECK(!lab::check_brain_lab_setup(setup, error));
    OA_CHECK(error == "seat 2: the built-in player has no options");

    setup = lab::brain_lab_first_setup("Ashap Plateau");
    setup.seats[0].brain = "Not An Id";
    OA_CHECK(!lab::check_brain_lab_setup(setup, error));
    OA_CHECK(error == "seat 1: Not An Id is not builtin, a brain id or a folder");
    setup.seats[0].brain = "steady-commander";
    setup.seats[0].level = "anything";
    setup.seats[0].options.emplace_back("aggression", "high");
    OA_CHECK(lab::check_brain_lab_setup(setup, error));
    setup.seats[0].brain = "./brains/Work In Progress";
    OA_CHECK(lab::check_brain_lab_setup(setup, error));
    setup.seats[0].brain = "C:\\Brains\\mine";
    OA_CHECK(lab::check_brain_lab_setup(setup, error));

    setup = lab::brain_lab_first_setup("Ashap Plateau");
    setup.seats[0].side = -1;
    OA_CHECK(!lab::check_brain_lab_setup(setup, error));
    OA_CHECK(error == "seat 1: a side is a whole number from 0");

    setup = lab::brain_lab_first_setup("Ashap Plateau");
    setup.seats[0].team = 6;
    OA_CHECK(!lab::check_brain_lab_setup(setup, error));
    OA_CHECK(error == "seat 1: a team is none or 1 to 5");

    // Two seats on one team play against nobody; on two teams, or one on a
    // team and one alone, they face each other.
    setup = lab::brain_lab_first_setup("Ashap Plateau");
    setup.seats[0].team = 2;
    setup.seats[1].team = 2;
    OA_CHECK(!lab::check_brain_lab_setup(setup, error));
    OA_CHECK(error == "every seat is on one team, so nobody plays against anybody");
    setup.seats[1].team = 3;
    OA_CHECK(lab::check_brain_lab_setup(setup, error));
    setup.seats[1].team = lab::brain_lab_no_team;
    OA_CHECK(lab::check_brain_lab_setup(setup, error));
}

void a_setup_file_is_read() {
    std::string error;
    const auto setup = read(
        "# A three-seat Brain Lab match.\n"
        "brain-lab: 1\n"
        "map: Ashap Plateau\n"
        "seats:\n"
        "  - brain: steady-commander\n"
        "    level: calm\n"
        "    side: 0\n"
        "    team: 1\n"
        "    options:\n"
        "      aggression: high\n"
        "      scouts: 3\n"
        "      cheats: false\n"
        "  - brain: builtin\n"
        "    level: medium\n"
        "    side: 1\n"
        "    team: none\n"
        "  - brain: ./work/idle-brain\n"
        "seed: 4242\n"
        "time-limit: 18000\n"
        "end: first-defeat\n",
        error,
        "/home/lab"
    );
    OA_CHECK(setup.has_value());
    OA_CHECK(error.empty());
    if (!setup)
        return;
    OA_CHECK(setup->map == "Ashap Plateau");
    OA_CHECK(setup->seats.size() == 3);
    OA_CHECK(setup->seats[0].brain == "steady-commander");
    OA_CHECK(setup->seats[0].level == "calm");
    OA_CHECK(setup->seats[0].side == 0);
    OA_CHECK(setup->seats[0].team == 1);
    OA_CHECK(setup->seats[0].options.size() == 3);
    OA_CHECK(setup->seats[0].options[0].first == "aggression");
    OA_CHECK(setup->seats[0].options[0].second == "high");
    OA_CHECK(setup->seats[0].options[1].second == "3");
    OA_CHECK(setup->seats[0].options[2].second == "false");
    OA_CHECK(setup->seats[1].brain == "builtin");
    OA_CHECK(setup->seats[1].team == lab::brain_lab_no_team);
    // A folder is read from the setup's own folder.
    OA_CHECK(setup->seats[2].brain == "/home/lab/./work/idle-brain");
    OA_CHECK(setup->seats[2].side == 0);
    OA_CHECK(setup->seed == 4242U);
    OA_CHECK(setup->time_limit == 18000U);
    OA_CHECK(setup->end == lab::BrainLabEndRule::first_defeat);

    // An absolute folder and a folder with no setup folder stay as written.
    const auto absolute = read(
        "brain-lab: 1\nmap: Ashap Plateau\nseats:\n  - brain: /brains/mine\n  - brain: "
        "builtin\n    side: 1\n",
        error,
        "/home/lab"
    );
    OA_CHECK(absolute.has_value());
    if (absolute)
        OA_CHECK(absolute->seats[0].brain == "/brains/mine");
    const auto relative = read(
        "brain-lab: 1\nmap: Ashap Plateau\nseats:\n  - brain: work/mine\n  - brain: builtin\n",
        error
    );
    OA_CHECK(relative.has_value());
    if (relative)
        OA_CHECK(relative->seats[0].brain == "work/mine");

    // JSON reads the same way.
    const auto json = read(
        R"({"brain-lab": 1, "map": "Ashap Plateau", "seats": [{"brain": "builtin"},)"
        R"( {"brain": "builtin", "side": 1, "team": 2}]})",
        error
    );
    OA_CHECK(json.has_value());
    if (json)
        OA_CHECK(json->seats[1].team == 2);
}

void a_bad_setup_file_is_refused_with_its_place() {
    expect_refused("map: Ashap Plateau\n", "line 1, column 1: a setup starts with brain-lab: 1");
    expect_refused("brain-lab: 2\nmap: A\n", "a setup starts with brain-lab: 1");
    expect_refused(
        "brain-lab: 1\nmap: A\nseats: []\nweather: rain\n",
        "line 4, column 1: a setup has no key "
        "weather"
    );
    expect_refused("brain-lab: 1\nmap: A\n", "a setup lists its seats");
    expect_refused("brain-lab: 1\nmap: A\nseats: []\n", "a Brain Lab match has 2 to 10 seats");
    expect_refused(
        "brain-lab: 1\nmap: A\nseats:\n  - level: hard\n  - brain: builtin\n",
        "line 4, column 5: a seat names its brain"
    );
    expect_refused(
        "brain-lab: 1\nmap: A\nseats:\n  - brain: builtin\n    colour: 3\n  - brain: builtin\n",
        "line 5, column 5: a seat has no key colour"
    );
    expect_refused(
        "brain-lab: 1\nmap: A\nseats:\n  - brain: builtin\n    side: -1\n  - brain: builtin\n",
        "side is a whole number from 0"
    );
    expect_refused(
        "brain-lab: 1\nmap: A\nseats:\n  - brain: builtin\n    side: 1.0\n  - brain: builtin\n",
        "side is a whole number from 0"
    );
    expect_refused(
        "brain-lab: 1\nmap: A\nseats:\n  - brain: builtin\n    team: 6\n  - brain: builtin\n",
        "team is none or a whole number from 1 to 5"
    );
    expect_refused(
        "brain-lab: 1\nmap: A\nseats:\n  - brain: builtin\n    team: 0\n  - brain: builtin\n",
        "team is none or a whole number from 1 to 5"
    );
    expect_refused(
        "brain-lab: 1\nmap: A\nseats:\n  - brain: builtin\n  - brain: builtin\nseed: 4294967296\n",
        "seed is a whole number from 0 to 4294967295"
    );
    expect_refused(
        "brain-lab: 1\nmap: A\nseats:\n  - brain: builtin\n  - brain: builtin\nend: sudden\n",
        "end is last-standing or first-defeat"
    );
    expect_refused(
        "brain-lab: 1\nmap: A\nseats:\n  - brain: builtin\n    options: [a]\n  - brain: builtin\n",
        "options is a mapping of option ids to values"
    );
    expect_refused("brain-lab: 1\nmap: A\nseats:\n\t- brain: builtin\n", "line 4");
    std::string eleven = "brain-lab: 1\nmap: A\nseats:\n";
    for (int seat = 0; seat < 11; ++seat)
        eleven += "  - brain: builtin\n";
    expect_refused(eleven, "a Brain Lab match has at most 10 seats");
    expect_refused(
        "brain-lab: 1\nmap: A\nseats:\n  - brain: builtin\n    team: 1\n  - brain: builtin\n    "
        "team: 1\n",
        "every seat is on one team"
    );
    std::string long_text(lab::brain_lab_setup_most_bytes + 1, ' ');
    expect_refused(long_text, "the setup is longer than 64 KiB");
}

void a_written_setup_reads_back_the_same() {
    lab::BrainLabSetup setup = lab::brain_lab_first_setup("Ashap Plateau");
    lab::brain_lab_set_seat_count(setup, 4);
    setup.seats[0].brain = "steady-commander";
    setup.seats[0].level = "firm";
    setup.seats[0].options = {{"aggression", "high"}, {"scouts", "3"}, {"aggression", "low"}};
    setup.seats[1].team = 2;
    setup.seats[2].brain = "/home/lab/work in progress";
    setup.seats[3].team = 2;
    setup.seats[3].level = "easy";
    setup.seed = 0;
    setup.time_limit = 9000;
    setup.end = lab::BrainLabEndRule::first_defeat;
    const std::string text = lab::write_brain_lab_setup(setup);
    OA_CHECK(text.starts_with("brain-lab: 1\nmap: Ashap Plateau\nseats:\n"));
    OA_CHECK(text.ends_with("seed: 0\ntime-limit: 9000\nend: first-defeat\n"));
    std::string error;
    const auto back = read(text, error, "/elsewhere");
    OA_CHECK(back.has_value());
    if (!back)
        return;
    OA_CHECK(back->map == setup.map);
    OA_CHECK(back->seats.size() == 4);
    OA_CHECK(back->seats[0].brain == "steady-commander");
    OA_CHECK(back->seats[0].level == "firm");
    // The later value of one id replaced the earlier.
    OA_CHECK(back->seats[0].options.size() == 2);
    OA_CHECK(back->seats[0].options[0].second == "low");
    OA_CHECK(back->seats[0].options[1].second == "3");
    OA_CHECK(back->seats[1].team == 2);
    OA_CHECK(back->seats[2].brain == "/home/lab/work in progress");
    OA_CHECK(back->seats[3].level == "easy");
    OA_CHECK(back->seats[3].side == 1);
    OA_CHECK(back->seed == 0U);
    OA_CHECK(back->time_limit == 9000U);
    OA_CHECK(back->end == lab::BrainLabEndRule::first_defeat);

    // A plain setup leaves out what is unset.
    const std::string plain = lab::write_brain_lab_setup(lab::brain_lab_first_setup("Ashap"));
    const std::string expected =
        "brain-lab: 1\nmap: Ashap\nseats:\n  - { brain: builtin, side: 0 }\n  - { brain: "
        "builtin, side: 1 }\n";
    OA_CHECK(plain == expected);
    if (plain != expected)
        std::fprintf(stderr, "plain setup:\n%s", plain.c_str());
}

void teams_map_to_alliances() {
    OA_CHECK(lab::brain_lab_alliance(lab::brain_lab_no_team) == 5);
    OA_CHECK(lab::brain_lab_alliance(1) == 0);
    OA_CHECK(lab::brain_lab_alliance(5) == 4);
    OA_CHECK(lab::brain_lab_alliance(6) == 5);
}

lab::BrainLabResult end_of(
    const std::vector<lab::BrainLabSeat>& seats,
    std::vector<uint32_t> live,
    uint32_t tick = 100,
    uint32_t limit = 0,
    lab::BrainLabEndRule rule = lab::BrainLabEndRule::last_standing
) {
    return lab::brain_lab_end(seats, live, tick, limit, rule);
}

void the_match_ends_by_teams() {
    std::vector<lab::BrainLabSeat> seats(4);
    // Four seats alone: one standing wins; two standing go on.
    OA_CHECK(end_of(seats, {3, 4, 5, 6}).reason == lab::BrainLabEnd::going);
    OA_CHECK(end_of(seats, {0, 4, 0, 6}).reason == lab::BrainLabEnd::going);
    lab::BrainLabResult won = end_of(seats, {0, 0, 7, 0});
    OA_CHECK(won.reason == lab::BrainLabEnd::last_standing);
    OA_CHECK(won.winners == 0b0100);
    OA_CHECK(won.defeated == 0b1011);
    lab::BrainLabResult draw = end_of(seats, {0, 0, 0, 0});
    OA_CHECK(draw.reason == lab::BrainLabEnd::draw);
    OA_CHECK(draw.winners == 0);
    OA_CHECK(draw.defeated == 0b1111);
    // A seat past the units given has none.
    OA_CHECK(end_of(seats, {1}).reason == lab::BrainLabEnd::last_standing);

    // Teams 1 and 2: a team stands while any seat of it has units.
    seats[0].team = 1;
    seats[1].team = 2;
    seats[2].team = 1;
    seats[3].team = 2;
    OA_CHECK(end_of(seats, {0, 0, 5, 1}).reason == lab::BrainLabEnd::going);
    won = end_of(seats, {0, 0, 5, 0});
    OA_CHECK(won.reason == lab::BrainLabEnd::last_standing);
    OA_CHECK(won.winners == 0b0100);
    won = end_of(seats, {2, 0, 5, 0});
    OA_CHECK(won.winners == 0b0101);

    // First defeat ends once a team falls, with no winner while two stand.
    seats[2].team = lab::brain_lab_no_team;
    const lab::BrainLabResult first =
        end_of(seats, {4, 4, 0, 4}, 100, 0, lab::BrainLabEndRule::first_defeat);
    OA_CHECK(first.reason == lab::BrainLabEnd::first_defeat);
    OA_CHECK(first.winners == 0);
    OA_CHECK(first.defeated == 0b0100);
    // A seat with no units on a team that still stands is not a fallen team.
    OA_CHECK(
        end_of(seats, {4, 0, 4, 4}, 100, 0, lab::BrainLabEndRule::first_defeat).reason ==
        lab::BrainLabEnd::going
    );
    OA_CHECK(end_of(seats, {4, 4, 0, 4}).reason == lab::BrainLabEnd::going);
}

void the_match_ends_at_its_time_limit() {
    const std::vector<lab::BrainLabSeat> seats(2);
    OA_CHECK(end_of(seats, {1, 1}, 899, 900).reason == lab::BrainLabEnd::going);
    const lab::BrainLabResult time = end_of(seats, {1, 1}, 900, 900);
    OA_CHECK(time.reason == lab::BrainLabEnd::time);
    OA_CHECK(time.winners == 0);
    OA_CHECK(end_of(seats, {1, 1}, 100000, 0).reason == lab::BrainLabEnd::going);
    // The units rule wins on the tick the time runs out.
    OA_CHECK(end_of(seats, {1, 0}, 900, 900).reason == lab::BrainLabEnd::last_standing);
}

void the_report_prints_fixed_lines() {
    std::ostringstream out;
    lab::write_brain_lab_heading(out, "Ashap Plateau", 10, 4242, 600);
    lab::write_brain_lab_seat(out, 1, "steady-commander", "1.2", "calm", 0, 1);
    lab::write_brain_lab_seat(out, 2, "", "", "hard", 1, lab::brain_lab_no_team);
    lab::BrainLabResult result;
    result.reason = lab::BrainLabEnd::last_standing;
    result.winners = 0b101;
    lab::write_brain_lab_end(out, 1234, result);
    result.reason = lab::BrainLabEnd::going;
    result.winners = 0;
    lab::write_brain_lab_end(out, 600, result);
    lab::BrainLabTotals totals;
    totals.units = 3;
    totals.built = 4;
    totals.lost = 1;
    totals.kills = 2;
    totals.metal = 500;
    totals.energy = 750;
    totals.metal_produced = 61;
    totals.energy_produced = 812;
    lab::write_brain_lab_totals(out, 2, totals, "built-in");
    totals.has_instructions = true;
    totals.instructions = 99;
    lab::write_brain_lab_totals(out, 1, totals, "stopped-at 300");
    lab::write_brain_lab_stopped(out, 1, "brain.lua:3: boom");
    lab::write_brain_lab_unseated(out, 3, "idle-brain", "the brain could not be read");
    lab::write_brain_lab_refused(out, "the map holds 4 start positions");
    lab::write_brain_lab_digest(out, 0x00ab'cdef'0123'4567ULL);
    OA_CHECK(
        out.str() ==
        "brain lab: map Ashap Plateau seats 10 seed 4242 ticks 600\n"
        "brain lab: seat 1 steady-commander 1.2 level calm side 0 team 1\n"
        "brain lab: seat 2 built-in level hard side 1 team none\n"
        "brain lab: end tick 1234 winner 1,3 reason last-standing\n"
        "brain lab: end tick 600 winner none reason time\n"
        "brain lab: seat 2 units 3 built 4 lost 1 kills 2 metal 500 energy 750 metal-produced 61 "
        "energy-produced 812 instructions - status built-in\n"
        "brain lab: seat 1 units 3 built 4 lost 1 kills 2 metal 500 energy 750 metal-produced 61 "
        "energy-produced 812 instructions 99 status stopped-at 300\n"
        "brain lab: seat 1 stopped: brain.lua:3: boom\n"
        "brain lab: seat 3 idle-brain was not seated: the brain could not be read\n"
        "brain lab: cannot start: the map holds 4 start positions\n"
        "brain lab: digest 00abcdef01234567\n"
    );
    OA_CHECK(lab::brain_lab_seat_list(0) == "none");
    OA_CHECK(lab::brain_lab_seat_list(0b10'0000'0001) == "1,10");
    OA_CHECK(lab::brain_lab_end_word(lab::BrainLabEnd::game_rules) == "game-rules");
    OA_CHECK(lab::brain_lab_end_word(lab::BrainLabEnd::first_defeat) == "first-defeat");
    OA_CHECK(lab::brain_lab_end_word(lab::BrainLabEnd::draw) == "draw");
}

/// Returns the texts of lines, oldest first.
std::vector<std::string> texts(const std::vector<const lab::BrainLabLine*>& lines) {
    std::vector<std::string> found;
    for (const lab::BrainLabLine* line : lines)
        found.push_back(line->text);
    return found;
}

void brain_log_lines_have_kinds() {
    lab::BrainLabLineKind kind{};
    OA_CHECK(!lab::brain_lab_log_kind("brain log 1", kind));
    OA_CHECK(!lab::brain_lab_log_kind("tick 30 seat 2 brain", kind));
    OA_CHECK(!lab::brain_lab_log_kind("", kind));
    OA_CHECK(
        lab::brain_lab_log_kind("call onTick 30", kind) && kind == lab::BrainLabLineKind::call
    );
    OA_CHECK(
        lab::brain_lab_log_kind("move 12 1 2 3 0", kind) && kind == lab::BrainLabLineKind::order
    );
    OA_CHECK(
        lab::brain_lab_log_kind("order guard 12", kind) && kind == lab::BrainLabLineKind::order
    );
    OA_CHECK(
        lab::brain_lab_log_kind("stance 12 1 2", kind) && kind == lab::BrainLabLineKind::order
    );
    OA_CHECK(
        lab::brain_lab_log_kind("refused build 12", kind) && kind == lab::BrainLabLineKind::refused
    );
    OA_CHECK(
        lab::brain_lab_log_kind("section sort", kind) && kind == lab::BrainLabLineKind::section
    );
    OA_CHECK(lab::brain_lab_log_kind("draw 4 1", kind) && kind == lab::BrainLabLineKind::draw);
    OA_CHECK(
        lab::brain_lab_log_kind("own-draw 1 6 3", kind) && kind == lab::BrainLabLineKind::draw
    );
    uint32_t tick = 0;
    uint8_t seat = 0;
    OA_CHECK(lab::brain_lab_log_heading("tick 4000000000 seat 9 builtin", tick, seat));
    OA_CHECK(tick == 4000000000U && seat == 9);
    OA_CHECK(!lab::brain_lab_log_heading("tick 30 seat 2 human", tick, seat));
    OA_CHECK(!lab::brain_lab_log_heading("tick x seat 2 brain", tick, seat));
    OA_CHECK(!lab::brain_lab_log_heading("tick 5000000000 seat 2 brain", tick, seat));
}

void the_console_keeps_each_seat_and_kind() {
    lab::BrainLabStreams streams;
    streams.reset(3);
    streams.take_log("brain log 1\n");
    streams.take_log("tick 0 seat 0 brain\ncall fits\n");
    streams.take_print(0, 1, "hello");
    streams.take_log("tick 1 seat 1 builtin\ndraw 4 1\nmove 7 1 2 3 0\n");
    streams.take_log("tick 1 seat 0 brain\ncall onTick 1\nsection economy\nrefused build 12\n");
    // A seat outside the match is dropped.
    streams.take_log("tick 1 seat 5 brain\ncall onTick 1\n");
    streams.take_print(7, 1, "nobody");
    const lab::BrainLabKinds every = lab::brain_lab_every_kind;
    OA_CHECK(streams.count(lab::brain_lab_every_seat, every) == 7);
    OA_CHECK(streams.count(0b001, every) == 5);
    OA_CHECK(streams.count(0b010, every) == 2);
    OA_CHECK(streams.count(lab::brain_lab_every_seat, lab::brain_lab_shown_kinds) == 4);
    const std::vector<std::string> every_line{
        "call fits",
        "hello",
        "draw 4 1",
        "move 7 1 2 3 0",
        "call onTick 1",
        "section economy",
        "refused build 12"
    };
    OA_CHECK(texts(streams.lines(lab::brain_lab_every_seat, every, 0, 10)) == every_line);
    // The newest two left out, the three before them, oldest first.
    const std::vector<std::string> middle{"draw 4 1", "move 7 1 2 3 0", "call onTick 1"};
    OA_CHECK(texts(streams.lines(lab::brain_lab_every_seat, every, 2, 3)) == middle);
    const std::vector<const lab::BrainLabLine*> refused =
        streams.lines(0b001, lab::brain_lab_kind_bit(lab::BrainLabLineKind::refused), 0, 5);
    OA_CHECK(refused.size() == 1 && refused[0]->tick == 1 && refused[0]->seat == 0);
    const uint64_t hello =
        streams.lines(0b001, lab::brain_lab_kind_bit(lab::BrainLabLineKind::print), 0, 1)
            .front()
            ->number;
    OA_CHECK(streams.newer_than(lab::brain_lab_every_seat, every, hello) == 5);
    OA_CHECK(streams.newer_than(0b001, every, hello) == 3);

    // A section the seat was not in before marks its tick.
    OA_CHECK(streams.marks().size() == 1);
    OA_CHECK(streams.marks()[0].kind == lab::BrainLabMarkKind::section);
    OA_CHECK(streams.marks()[0].label == "economy" && streams.marks()[0].tick == 1);
    // The same section on the next turn marks nothing; a new one does.
    streams.take_log("tick 2 seat 0 brain\nsection economy\n");
    OA_CHECK(streams.marks().size() == 1);
    streams.take_log("tick 3 seat 0 brain\nsection economy\nsection army\n");
    OA_CHECK(streams.marks().size() == 2 && streams.marks()[1].label == "army");
    // The refusal marks the tick its seat is sampled on.
    lab::BrainLabSample sampled;
    sampled.tick = 3;
    streams.take_sample(0, sampled);
    OA_CHECK(streams.marks().size() == 3);
    OA_CHECK(streams.marks()[2].kind == lab::BrainLabMarkKind::refusal);
    OA_CHECK(streams.marks()[2].label == "build" && streams.marks()[2].tick == 3);
    // Refusals the seat's counts give have a line of their own.
    streams.take_refusals(1, 3, 2, "not-seen 2");
    streams.take_sample(1, sampled);
    OA_CHECK(streams.marks().size() == 4 && streams.marks()[3].label == "not-seen");
    OA_CHECK(streams.marks()[3].count == 2 && streams.totals(1).refused == 2);
    const std::vector<std::string> refusal_line{"refused not-seen 2"};
    OA_CHECK(
        texts(
            streams.lines(0b010, lab::brain_lab_kind_bit(lab::BrainLabLineKind::refused), 0, 1)
        ) == refusal_line
    );

    // A stop keeps the error, then each line of its traceback, and marks.
    streams.take_stop(
        2, 9, "steady: onTick: brain.lua:3: boom", "stack traceback:\n\tbrain.lua:3: in f\n"
    );
    const std::vector<const lab::BrainLabLine*> stop =
        streams.lines(0b100, lab::brain_lab_kind_bit(lab::BrainLabLineKind::stop), 0, 5);
    OA_CHECK(stop.size() == 3);
    OA_CHECK(stop[0]->text == "steady: onTick: brain.lua:3: boom" && !stop[0]->traceback);
    OA_CHECK(stop[1]->traceback && stop[2]->text == "brain.lua:3: in f");
    OA_CHECK(streams.totals(2).stopped && streams.totals(2).stop_tick == 9);
    OA_CHECK(streams.marks().back().kind == lab::BrainLabMarkKind::stop);

    // A long line is cut, and each kind keeps its newest lines only.
    streams.take_print(1, 10, std::string(2000, 'x'));
    OA_CHECK(
        streams.lines(0b010, lab::brain_lab_kind_bit(lab::BrainLabLineKind::print), 0, 1)
            .front()
            ->text.size() == lab::BrainLabStreams::line_bytes
    );
    for (std::size_t index = 0; index < lab::BrainLabStreams::lines_per_kind + 10; ++index)
        streams.take_log("tick 11 seat 1 builtin\ndraw 4 1\n");
    OA_CHECK(
        streams.count(0b010, lab::brain_lab_kind_bit(lab::BrainLabLineKind::draw)) ==
        lab::BrainLabStreams::lines_per_kind
    );
    // The print of that seat is still there.
    OA_CHECK(streams.count(0b010, lab::brain_lab_kind_bit(lab::BrainLabLineKind::print)) == 1);

    streams.reset(2);
    OA_CHECK(streams.count(lab::brain_lab_every_seat, every) == 0 && streams.marks().empty());
    OA_CHECK(!streams.totals(0).sampled && !streams.totals(2).sampled);
}

void samples_count_orders_and_fold_the_timeline() {
    lab::BrainLabStreams streams;
    streams.reset(2);
    streams.take_log("tick 1 seat 0 brain\nmove 7 1 2 3 0\nbuild 7 3 1 2 3\nrefused attack 7\n");
    lab::BrainLabSample sample;
    sample.tick = 1;
    sample.metal = 1000;
    sample.energy = 800;
    sample.units = 3;
    sample.army = 50;
    sample.brain = true;
    sample.sandbox = true;
    sample.instructions = 4000;
    sample.budget = 2000000;
    sample.bank = 30000000;
    sample.bank_limit = 60000000;
    sample.memory = 3 * 1024 * 1024 / 2;
    streams.take_sample(0, sample);
    lab::BrainLabSeatTotals totals = streams.totals(0);
    OA_CHECK(totals.sampled && totals.latest.orders == 2 && totals.latest.refused == 1);
    OA_CHECK(totals.orders == 2 && totals.refused == 1);
    // The counts start again from the next sample.
    sample.tick = 2;
    streams.take_sample(0, sample);
    totals = streams.totals(0);
    OA_CHECK(totals.latest.orders == 0 && totals.refused == 1);
    OA_CHECK(streams.first_tick() == 1 && streams.last_tick() == 2);

    // The seat bar's cells.
    namespace panels = oa::app::brain_lab_panels;
    OA_CHECK(panels::cell_text(totals, panels::Column::metal) == "1000");
    OA_CHECK(panels::cell_text(totals, panels::Column::instructions) == "4000/2M");
    OA_CHECK(panels::cell_text(totals, panels::Column::bank) == "50%");
    OA_CHECK(panels::cell_text(totals, panels::Column::memory) == "1.5 MiB");
    OA_CHECK(panels::cell_text(totals, panels::Column::refused) == "1");
    OA_CHECK(panels::cell_text(streams.totals(1), panels::Column::metal) == "-");
    lab::BrainLabSeatTotals builtin;
    builtin.sampled = true;
    OA_CHECK(panels::cell_text(builtin, panels::Column::instructions) == "-");
    OA_CHECK(panels::short_number(9999) == "9999");
    OA_CHECK(panels::short_number(12500) == "12.5k");
    OA_CHECK(panels::short_number(125000) == "125k");
    OA_CHECK(panels::short_number(3000000) == "3M");
    OA_CHECK(panels::short_number(-12500) == "-12.5k");
    OA_CHECK(panels::short_bytes(640 * 1024) == "640 KiB");

    // A full timeline folds every seat's to half and doubles the ticks a point.
    streams.reset(2);
    for (uint32_t tick = 1; tick <= lab::BrainLabStreams::timeline_points; ++tick) {
        for (uint8_t seat = 0; seat < 2; ++seat) {
            lab::BrainLabSample at;
            at.tick = tick;
            at.units = tick;
            at.instructions = tick == 7 ? 999 : 1;
            streams.take_sample(seat, at);
        }
    }
    OA_CHECK(streams.timeline(0).size() == lab::BrainLabStreams::timeline_points);
    OA_CHECK(streams.ticks_a_point() == 1);
    for (uint8_t seat = 0; seat < 2; ++seat) {
        lab::BrainLabSample at;
        at.tick = lab::BrainLabStreams::timeline_points + 1;
        at.units = 5;
        streams.take_sample(seat, at);
    }
    OA_CHECK(streams.ticks_a_point() == 2);
    const std::vector<lab::BrainLabPoint>& points = streams.timeline(1);
    OA_CHECK(points.size() == lab::BrainLabStreams::timeline_points / 2 + 1);
    OA_CHECK(points[0].first_tick == 1 && points[0].last_tick == 2 && points[0].units == 2);
    // A folded point keeps the most instructions of its ticks.
    OA_CHECK(points[3].first_tick == 7 && points[3].instructions == 999);
    // The next sample joins the last point until it holds two ticks.
    for (uint8_t seat = 0; seat < 2; ++seat) {
        lab::BrainLabSample at;
        at.tick = lab::BrainLabStreams::timeline_points + 2;
        at.units = 6;
        streams.take_sample(seat, at);
    }
    OA_CHECK(streams.timeline(1).size() == lab::BrainLabStreams::timeline_points / 2 + 1);
    OA_CHECK(streams.timeline(1).back().units == 6);
}

/// Checks that no control of a layout lies outside the battlefield or meets another.
void controls_fit(const oa::app::brain_lab_panels::Layout& laid, std::string_view size) {
    for (const oa::ui::kit::Control& control : laid.list.controls) {
        const oa::ui::kit::Rect& rect = control.rect;
        const bool inside = rect.x >= 0 && rect.y >= 0 && rect.width > 0 && rect.height > 0 &&
                            rect.x + rect.width <= laid.size.x &&
                            rect.y + rect.height <= laid.size.y;
        OA_CHECK(inside);
        if (!inside)
            std::fprintf(
                stderr,
                "%s lies outside at %.*s\n",
                control.name.c_str(),
                int(size.size()),
                size.data()
            );
        for (const oa::ui::kit::Control& other : laid.list.controls) {
            if (&other == &control)
                continue;
            const oa::ui::kit::Rect& with = other.rect;
            const bool meet = rect.x < with.x + with.width && with.x < rect.x + rect.width &&
                              rect.y < with.y + with.height && with.y < rect.y + rect.height;
            OA_CHECK(!meet);
            if (meet)
                std::fprintf(
                    stderr,
                    "%s meets %s at %.*s\n",
                    control.name.c_str(),
                    other.name.c_str(),
                    int(size.size()),
                    size.data()
                );
        }
    }
}

void the_panels_fit_three_battlefields() {
    namespace panels = oa::app::brain_lab_panels;
    panels::Words words;
    words.whole_map = "Whole map";
    words.columns = {
        "Metal",
        "Energy",
        "Units",
        "Army",
        "Orders",
        "Refused",
        "Instructions",
        "Bank",
        "Lua memory"
    };
    words.kinds = {"Prints", "Calls", "Orders", "Refused", "Sections", "Draws", "Stops"};
    words.all_seats = "All seats";
    words.pause = "Pause";
    words.resume = "Resume";
    words.step = "Step";
    words.run_to = "Run to tick";
    words.run = "Run";
    // The battlefields of 640x480, 1280x720 and 1920x1080 windows at the chrome's scale.
    const std::array<std::pair<oa::ui::kit::Point, std::string_view>, 3> sizes{{
        {{512, 416}, "640x480"},
        {{1152, 656}, "1280x720"},
        {{896, 508}, "1920x1080"},
    }};
    for (const auto& [size, name] : sizes) {
        for (const std::size_t seats : {std::size_t{2}, std::size_t{10}}) {
            const panels::Layout laid = panels::lay_out(size, seats, words, nullptr);
            controls_fit(laid, name);
            OA_CHECK(laid.rows.size() == seats && laid.seat_filters.size() == seats);
            OA_CHECK(laid.line_rows >= 3);
            OA_CHECK(laid.graphs[3].height >= 8);
            OA_CHECK(laid.dock.y >= laid.seat_bar.y + laid.seat_bar.height);
            // Every column keeps its least width, and the names keep theirs.
            OA_CHECK(laid.name_column.width >= 64);
            OA_CHECK(panels::covers(laid, {laid.rows[0].x + 1, laid.rows[0].y + 1}));
            OA_CHECK(
                !panels::covers(laid, {laid.size.x / 2, laid.seat_bar.y + laid.seat_bar.height + 2})
            );
            const oa::ui::kit::ControlId row =
                oa::ui::kit::hit(laid.list, {laid.rows[1].x + 30, laid.rows[1].y + 2});
            OA_CHECK(row == panels::seat_row + 1);
            OA_CHECK(
                oa::ui::kit::hit(laid.list, {laid.run_to.x + 2, laid.run_to.y + 2}) ==
                panels::run_to_field
            );
        }
    }
}

} // namespace

int main() {
    try {
        the_first_setup_is_two_built_in_players();
        the_seat_count_stays_between_two_and_ten();
        a_setup_is_checked();
        a_setup_file_is_read();
        a_bad_setup_file_is_refused_with_its_place();
        a_written_setup_reads_back_the_same();
        teams_map_to_alliances();
        the_match_ends_by_teams();
        the_match_ends_at_its_time_limit();
        the_report_prints_fixed_lines();
        brain_log_lines_have_kinds();
        the_console_keeps_each_seat_and_kind();
        samples_count_orders_and_fold_the_timeline();
        the_panels_fit_three_battlefields();
    } catch (const std::exception& failure) {
        std::fprintf(stderr, "app-brain-lab: %s\n", failure.what());
        return 1;
    }
    return oa::test::check_exit_status();
}
