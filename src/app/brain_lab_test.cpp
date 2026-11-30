// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A Brain Lab setup: its seats, its file, when its match ends, and the lines
// a headless one prints.

#include "oa/app/brain_lab.hpp"

#include "oa/test/check.hpp"

#include <array>
#include <cstdint>
#include <cstdio>
#include <exception>
#include <optional>
#include <span>
#include <sstream>
#include <string>
#include <string_view>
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
    } catch (const std::exception& failure) {
        std::fprintf(stderr, "app-brain-lab: %s\n", failure.what());
        return 1;
    }
    return oa::test::check_exit_status();
}
