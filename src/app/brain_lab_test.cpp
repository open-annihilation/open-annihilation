// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A Brain Lab setup: its seats, its file, its window (the seats, the map's
// preview with its start positions and the pointed seat's own, laid out at
// three sizes), when its match ends, and the lines a headless one prints; a
// windowed match's streams (its console lines, samples, timeline, marks,
// each unit's orders and each seat's brain.debug drawing), its panels'
// layout, the unit inspector's texts and rows, and the editor: the colours
// of Lua and its blocks that fold, a folder's files, saving with the syntax
// check, the places tracebacks name, Workbench copies, finding words, the
// keys and who has them, the brain.debug.pause calls read from the brain
// log, and the errors that suspended brains: their console lines, marks and
// rows over the editor's text, and the band of choices.

#include "oa/app/brain_lab.hpp"
#include "oa/app/brain_lab_editor.hpp"
#include "oa/app/brain_lab_inspector.hpp"
#include "oa/app/brain_lab_panels.hpp"
#include "oa/app/brain_lab_setup.hpp"
#include "oa/app/brain_lab_streams.hpp"

#include "oa/formats/fnt.hpp"
#include "oa/test/check.hpp"
#include "oa/test/scratch_directory.hpp"
#include "oa/ui/frontend_renderer.hpp"
#include "oa/ui/frontend_renderer/artless.hpp"
#include "oa/ui/kit/input.hpp"
#include "oa/ui/kit/layout.hpp"
#include "oa/ui/kit/looks.hpp"
#include "oa/ui/kit/text.hpp"
#include "oa/ui/kit/text_area.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <deque>
#include <exception>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <optional>
#include <span>
#include <sstream>
#include <string>
#include <string_view>
#include <system_error>
#include <tuple>
#include <utility>
#include <variant>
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
    // A reload, one that did not seat its code, and the match they changed.
    std::ostringstream reloads;
    lab::write_brain_lab_reload(reloads, 1, 900, "lab-keeper", "1.1", "stored", 24, "");
    lab::write_brain_lab_reload(
        reloads, 2, 1200, "lab-keeper", "1.2", "absent", 0, "brain.lua:3: '=' expected"
    );
    const std::vector<lab::BrainLabReload> made{{0, 900}, {1, 1200}};
    lab::write_brain_lab_changed(reloads, made);
    lab::write_brain_lab_changed(reloads, {});
    OA_CHECK(
        reloads.str() ==
        "brain lab: reload seat 1 at tick 900: lab-keeper 1.1, save stored 24 bytes\n"
        "brain lab: reload seat 2 at tick 1200: lab-keeper 1.2, save absent 0 bytes, not "
        "seated: brain.lua:3: '=' expected\n"
        "brain lab: changed by a reload at tick 900; reloads 1@900 2@1200\n"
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
    OA_CHECK(
        lab::brain_lab_log_kind("debug circle seat 1 2 3", kind) &&
        kind == lab::BrainLabLineKind::debug
    );
    OA_CHECK(
        lab::brain_lab_log_kind("debug dropped 4", kind) && kind == lab::BrainLabLineKind::debug
    );
    OA_CHECK(
        (lab::brain_lab_shown_kinds & lab::brain_lab_kind_bit(lab::BrainLabLineKind::debug)) == 0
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
    streams.take_refusals(1, 3, 2, "not_seen 2");
    streams.take_sample(1, sampled);
    OA_CHECK(streams.marks().size() == 4 && streams.marks()[3].label == "not_seen");
    OA_CHECK(streams.marks()[3].count == 2 && streams.totals(1).refused == 2);
    const std::vector<std::string> refusal_line{"refused not_seen 2"};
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

    // A reload that did not seat its code leaves the stop marked; one that
    // did plays again. Each is a line among the sections, and a mark.
    streams.take_reload(2, 9, "Not reloaded at tick 9: broken", false);
    OA_CHECK(streams.totals(2).stopped);
    streams.take_reload(2, 12, "Reloaded at tick 12.", true);
    OA_CHECK(!streams.totals(2).stopped);
    const std::vector<std::string> reload_lines{
        "Not reloaded at tick 9: broken", "Reloaded at tick 12."
    };
    OA_CHECK(
        texts(
            streams.lines(0b100, lab::brain_lab_kind_bit(lab::BrainLabLineKind::section), 0, 2)
        ) == reload_lines
    );
    OA_CHECK(
        streams.marks().back().kind == lab::BrainLabMarkKind::reload &&
        streams.marks().back().tick == 12 && streams.marks().back().seat == 2
    );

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

void debug_lines_are_shapes() {
    lab::BrainLabShape shape;
    OA_CHECK(lab::brain_lab_debug_shape("debug line seat 8 -8 72 3", shape));
    OA_CHECK(shape.kind == lab::BrainLabShapeKind::line && shape.seat_colour);
    OA_CHECK(shape.x == 8 && shape.z == -8 && shape.to_x == 72 && shape.to_z == 3);
    OA_CHECK(lab::brain_lab_debug_shape("debug circle #ff8000 40 41 24", shape));
    OA_CHECK(shape.kind == lab::BrainLabShapeKind::circle && !shape.seat_colour);
    OA_CHECK(shape.colour == 0xff8000U && shape.x == 40 && shape.z == 41 && shape.radius == 24);
    OA_CHECK(lab::brain_lab_debug_shape("debug text #00ff00 -32768 32767 two words  here", shape));
    OA_CHECK(shape.kind == lab::BrainLabShapeKind::text && shape.colour == 0x00ff00U);
    OA_CHECK(shape.x == -32768 && shape.z == 32767 && shape.text == "two words  here");
    OA_CHECK(lab::brain_lab_debug_shape("debug mark seat 251 3 lead", shape));
    OA_CHECK(shape.kind == lab::BrainLabShapeKind::mark && shape.seat_colour);
    OA_CHECK(shape.unit == 251 && shape.generation == 3 && shape.text == "lead");
    OA_CHECK(lab::brain_lab_debug_shape("debug mark #000000 7 1", shape));
    OA_CHECK(shape.unit == 7 && shape.text.empty() && !shape.seat_colour && shape.colour == 0);
    for (const std::string_view bad : {
             "debug dropped 3",
             "debug line seat 1 2 3",
             "debug line seat 1 2 3 4 5",
             "debug line #FF0000 1 2 3 4",
             "debug line #ff00 1 2 3 4",
             "debug line red 1 2 3 4",
             "debug circle seat 1 2 0",
             "debug circle seat 1 2 x",
             "debug text seat 1 2",
             "debug mark seat 70000 1",
             "debug square seat 1 2 3",
             "section debug",
         }) {
        const bool read = lab::brain_lab_debug_shape(bad, shape);
        OA_CHECK(!read);
        if (read)
            std::fprintf(stderr, "read %.*s\n", int(bad.size()), bad.data());
    }
    uint32_t dropped = 0;
    OA_CHECK(lab::brain_lab_debug_dropped("debug dropped 49", dropped) && dropped == 49);
    OA_CHECK(!lab::brain_lab_debug_dropped("debug dropped", dropped));
    OA_CHECK(!lab::brain_lab_debug_dropped("debug line seat 1 2 3 4", dropped));
}

void each_brain_turn_draws_anew() {
    lab::BrainLabStreams streams;
    streams.reset(2);
    OA_CHECK(!streams.drawing(0).drawn && streams.drawing(0).shapes.empty());
    streams.take_log(
        "tick 4 seat 0 brain\ncall onTick 4\ndebug line seat 1 2 3 4\n"
        "debug circle #ff0000 5 6 7\ndebug text seat 8 9 hello\n"
    );
    const lab::BrainLabDrawing& first = streams.drawing(0);
    OA_CHECK(first.drawn && first.tick == 4 && first.shapes.size() == 3 && first.dropped == 0);
    OA_CHECK(first.shapes[2].kind == lab::BrainLabShapeKind::text);
    // The lines are console lines too, of their own kind.
    const lab::BrainLabKinds debug = lab::brain_lab_kind_bit(lab::BrainLabLineKind::debug);
    OA_CHECK(streams.count(0b01, debug) == 3);
    OA_CHECK(streams.count(0b01, lab::brain_lab_shown_kinds) == 0);
    // The built-in player's turn leaves it; another seat's is its own.
    streams.take_log("tick 5 seat 0 builtin\ndraw 4 1\n");
    streams.take_log("tick 5 seat 1 brain\ndebug mark seat 9 1 x\n");
    OA_CHECK(streams.drawing(0).shapes.size() == 3 && streams.drawing(0).tick == 4);
    OA_CHECK(streams.drawing(1).shapes.size() == 1 && streams.drawing(1).tick == 5);
    // The next brain turn replaces it, even with nothing.
    streams.take_log("tick 5 seat 0 brain\ncall onTick 5\n");
    OA_CHECK(streams.drawing(0).drawn && streams.drawing(0).shapes.empty());
    OA_CHECK(streams.drawing(0).tick == 5);
    // A turn keeps 256 shapes, and counts the ones past them and the ones
    // its log left out.
    std::string many = "tick 6 seat 0 brain\n";
    for (int index = 0; index < 300; ++index)
        many += "debug line seat " + std::to_string(index) + " 0 0 0\n";
    many += "debug dropped 10\n";
    streams.take_log(many);
    OA_CHECK(streams.drawing(0).shapes.size() == lab::BrainLabStreams::shapes_a_turn);
    OA_CHECK(streams.drawing(0).shapes.back().x == 255);
    OA_CHECK(streams.drawing(0).dropped == 300 - 256 + 10);
    // A seat outside the match has none.
    OA_CHECK(!streams.drawing(5).drawn && streams.drawing(5).shapes.empty());
    streams.reset(2);
    OA_CHECK(!streams.drawing(0).drawn && streams.drawing(1).shapes.empty());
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

void order_lines_read_as_words() {
    lab::BrainLabNames names;
    names.unit_type = [](void*, uint16_t slot) {
        if (slot == 1)
            return std::string("ARMCOM");
        if (slot == 251)
            return std::string("CORAK");
        return std::string();
    };
    names.type_name = [](void*, uint16_t type) {
        return type == 68 ? std::string("ARMSOLAR") : std::string();
    };
    const auto words = [&names](std::string_view line) {
        return lab::brain_lab_order_words(line, names);
    };
    // Places in whole map units, units by number and type, types by name.
    OA_CHECK(words("build 1 68 136314880 0 140509184") == "build #1 ARMCOM: ARMSOLAR @ 2080, 2144");
    OA_CHECK(words("move 1 67108864 0 50331648 1") == "move #1 ARMCOM -> 1024, 768 queued");
    OA_CHECK(words("patrol 7 -65536 0 131072 0") == "patrol #7 -> -1, 2");
    OA_CHECK(words("attack 1 251") == "attack #1 ARMCOM -> #251 CORAK");
    OA_CHECK(words("attack_point 1 65536 0 131072") == "attack_point #1 ARMCOM @ 1, 2");
    OA_CHECK(words("queue 30 68 5") == "queue #30: ARMSOLAR x5");
    OA_CHECK(words("queue 30 69 5") == "queue #30: 69 x5");
    OA_CHECK(words("on 30 0") == "on #30: false");
    OA_CHECK(words("stance 251 0 2") == "stance #251 CORAK: move hold · fire at_will");
    OA_CHECK(words("assign 1 4") == "assign #1 ARMCOM: squad 4");
    OA_CHECK(words("refused build 1") == "refused build #1 ARMCOM");
    OA_CHECK(words("order reclaim 1 65536 0 65536 0") == "reclaim #1 ARMCOM @ 1, 1");
    OA_CHECK(words("order guard 1 251 1") == "guard #1 ARMCOM -> #251 CORAK queued");
    OA_CHECK(words("order requeue 30 68 2") == "requeue #30: ARMSOLAR x2");
    OA_CHECK(words("order state 30 3 1") == "state #30: 3 1");
    OA_CHECK(words("order cloak 1 1") == "cloak #1 ARMCOM: true");
    OA_CHECK(words("order stop 1") == "stop #1 ARMCOM");
    // A line that is not an order, or whose numbers cannot be read, has none.
    OA_CHECK(words("move 1 x 0 0 0").empty());
    OA_CHECK(words("build 1 68").empty());
    OA_CHECK(words("section economy").empty());
    OA_CHECK(lab::brain_lab_order_words("attack 1 251", {}) == "attack #1 -> #251");

    // The streams keep the log's own text and the words beside it; the
    // console and the inspector show the words.
    lab::BrainLabStreams streams;
    streams.reset(2);
    streams.set_names(names);
    streams.take_log("tick 5 seat 0 brain\nbuild 1 68 136314880 0 140509184\nsection economy\n");
    const std::deque<lab::BrainLabLine>& given = streams.unit_orders(1);
    OA_CHECK(given.size() == 1 && given.back().text == "build 1 68 136314880 0 140509184");
    OA_CHECK(given.back().words == "build #1 ARMCOM: ARMSOLAR @ 2080, 2144");
    OA_CHECK(lab::brain_lab_shown_text(given.back()) == given.back().words);
    const std::vector<const lab::BrainLabLine*> sections =
        streams.lines(1, lab::brain_lab_kind_bit(lab::BrainLabLineKind::section), 0, 4);
    OA_CHECK(sections.size() == 1 && lab::brain_lab_shown_text(*sections[0]) == "section economy");

    // The refusals the seat's counts give read as the brain API spells its
    // reasons, each with its count, one reason or more: `not_seen 1` is no
    // order to unit 1. The log's own refusal still names its unit.
    streams.take_refusals(0, 6, 1, "not_seen 1");
    streams.take_refusals(0, 7, 3, "dead 1 not_buildable 2");
    streams.take_log("tick 8 seat 0 brain\nrefused build 1\n");
    const std::vector<const lab::BrainLabLine*> refusals =
        streams.lines(1, lab::brain_lab_kind_bit(lab::BrainLabLineKind::refused), 0, 4);
    std::vector<std::string> shown;
    for (const lab::BrainLabLine* line : refusals)
        shown.push_back(lab::brain_lab_shown_text(*line));
    const std::vector<std::string> refusal_words{
        "refused not_seen 1", "refused dead 1 not_buildable 2", "refused build #1 ARMCOM"
    };
    OA_CHECK(shown == refusal_words);
    OA_CHECK(refusals.size() == 3 && refusals[0]->words.empty() && refusals[1]->words.empty());
    OA_CHECK(streams.unit_orders(1).size() == 2);
}

void a_hook_called_each_tick_folds_into_one_line() {
    lab::BrainLabStreams streams;
    streams.reset(2);
    const lab::BrainLabKinds calls = lab::brain_lab_kind_bit(lab::BrainLabLineKind::call);
    for (uint32_t tick = 10; tick <= 14; ++tick)
        streams.take_log(
            "tick " + std::to_string(tick) + " seat 0 brain\ncall onTick " + std::to_string(tick) +
            "\n"
        );
    std::vector<const lab::BrainLabLine*> shown = streams.lines(1, calls, 0, 10);
    OA_CHECK(shown.size() == 1);
    OA_CHECK(
        shown.size() == 1 && shown[0]->repeats == 4 && shown[0]->first_tick == 10 &&
        shown[0]->tick == 14
    );
    OA_CHECK(shown.size() == 1 && lab::brain_lab_shown_text(*shown[0]) == "call onTick x5 (10-14)");
    // The folded line moves to the newest place, after the print between.
    streams.take_print(0, 15, "between");
    streams.take_log("tick 15 seat 0 brain\ncall onTick 15\n");
    const lab::BrainLabKinds both = calls | lab::brain_lab_kind_bit(lab::BrainLabLineKind::print);
    shown = streams.lines(1, both, 0, 10);
    OA_CHECK(shown.size() == 2 && shown[0]->text == "between" && shown[1]->repeats == 5);
    // Another hook, a skipped tick, or a call with its own numbers stands alone.
    streams.take_log("tick 15 seat 0 brain\ncall onUnitIdle 12\n");
    streams.take_log("tick 15 seat 0 brain\ncall onUnitIdle 13\n");
    streams.take_log("tick 17 seat 0 brain\ncall onTick 17\n");
    shown = streams.lines(1, calls, 0, 10);
    OA_CHECK(shown.size() == 4);
    OA_CHECK(
        shown.size() == 4 && lab::brain_lab_shown_text(*shown[1]) == "call onUnitIdle 12" &&
        shown[3]->repeats == 0
    );
    // Each seat folds its own.
    streams.take_log("tick 17 seat 1 brain\ncall onTick 17\n");
    OA_CHECK(streams.lines(2, calls, 0, 10).size() == 1 && streams.count(3, calls) == 5);
}

void the_instructions_read_a_window_and_leave_the_opening_out() {
    lab::BrainLabStreams streams;
    streams.reset(2);
    const auto sample_at = [&streams](uint32_t tick, uint64_t instructions) {
        lab::BrainLabSample sample;
        sample.tick = tick;
        sample.brain = true;
        sample.sandbox = true;
        sample.budget = 2000000;
        sample.instructions = instructions;
        streams.take_sample(0, sample);
    };
    // The opening's fits and start: a tick of 22M, left out of the cell.
    streams.take_log("tick 1 seat 0 brain\ncall fits\ncall start\n");
    sample_at(1, 22400000);
    namespace panels = oa::app::brain_lab_panels;
    OA_CHECK(panels::cell_text(streams.totals(0), panels::Column::instructions) == "0/2M");
    OA_CHECK(streams.timeline(0).back().opening);
    // A burst every tenth tick reads as the burst for the window's ticks.
    for (uint32_t tick = 2; tick <= 20; ++tick)
        sample_at(tick, tick == 10 ? 8263 : 0);
    OA_CHECK(streams.totals(0).recent_instructions == 8263);
    OA_CHECK(panels::cell_text(streams.totals(0), panels::Column::instructions) == "8263/2M");
    OA_CHECK(!streams.timeline(0).back().opening);
    for (uint32_t tick = 21; tick <= 40; ++tick)
        sample_at(tick, 150);
    OA_CHECK(streams.totals(0).recent_instructions == 150);
}

void the_panels_layout_is_remembered() {
    namespace panels = oa::app::brain_lab_panels;
    panels::Memory memory;
    OA_CHECK(panels::memory_text(memory).empty());
    OA_CHECK(panels::memory_of("") == memory);
    memory.collapsed[static_cast<std::size_t>(panels::LabPanel::console)] = true;
    memory.collapsed[static_cast<std::size_t>(panels::LabPanel::seats)] = true;
    memory.collapsed_sections = lab::brain_lab_section_bit(lab::BrainLabSection::pieces) |
                                lab::brain_lab_section_bit(lab::BrainLabSection::threads);
    memory.dock_height = 180;
    memory.console_share = 40;
    memory.inspector_place = panels::Place{{true, 12}, {false, 64}};
    memory.inspector_size = {220, 300};
    const std::string text = panels::memory_text(memory);
    OA_CHECK(
        text == "collapsed=seats,console sections=threads,pieces dock=180 split=40 "
                "inspector=r12,t64 size=220x300"
    );
    OA_CHECK(panels::memory_of(text) == memory);
    // A word it does not know, or a value it cannot read, keeps the default.
    const panels::Memory read = panels::memory_of(
        "collapsed=dock,mirror dock=12 split=95 inspector=x1,t2 size=10x10 more=1"
    );
    OA_CHECK(read.collapsed[static_cast<std::size_t>(panels::LabPanel::dock)]);
    OA_CHECK(read.dock_height == 0 && read.console_share == 0 && !read.inspector_place);
    OA_CHECK(read.inspector_size.x == 0);

    // A place is measured from the nearer edges, and kept inside.
    const oa::ui::kit::Point size{1000, 600};
    const panels::Place place = panels::place_at(size, {700, 100, 250, 300});
    OA_CHECK(place.across.from_end && place.across.points == 50);
    OA_CHECK(!place.down.from_end && place.down.points == 100);
    const oa::ui::kit::Rect back = panels::rect_at(size, {250, 300}, place);
    OA_CHECK(back.x == 700 && back.y == 100 && back.width == 250 && back.height == 300);
    const oa::ui::kit::Rect smaller = panels::rect_at({600, 400}, {250, 300}, place);
    OA_CHECK(smaller.x == 300 && smaller.y == 100);
    const oa::ui::kit::Rect held = panels::rect_at({200, 200}, {250, 300}, place);
    OA_CHECK(held.x == 0 && held.y == 0);
}

void order_lines_name_their_unit() {
    uint16_t unit = 0;
    OA_CHECK(lab::brain_lab_order_unit("move 12 1 2 3 0", unit) && unit == 12);
    OA_CHECK(lab::brain_lab_order_unit("assign 251 4", unit) && unit == 251);
    OA_CHECK(lab::brain_lab_order_unit("stance 5001 1 2", unit) && unit == 5001);
    OA_CHECK(lab::brain_lab_order_unit("order requeue 7 1 2", unit) && unit == 7);
    OA_CHECK(lab::brain_lab_order_unit("refused build 30", unit) && unit == 30);
    OA_CHECK(!lab::brain_lab_order_unit("section sort", unit));
    OA_CHECK(!lab::brain_lab_order_unit("draw 4 1", unit));
    OA_CHECK(!lab::brain_lab_order_unit("call onTick 30", unit));
    OA_CHECK(!lab::brain_lab_order_unit("move", unit));
    OA_CHECK(!lab::brain_lab_order_unit("order guard", unit));
    OA_CHECK(!lab::brain_lab_order_unit("move x 1 2", unit));
    OA_CHECK(!lab::brain_lab_order_unit("move 70000 1 2", unit));
}

void each_unit_keeps_its_orders() {
    lab::BrainLabStreams streams;
    streams.reset(2);
    streams.take_log(
        "tick 10 seat 0 brain\nmove 12 1 2 3 0\nsection sort\nattack 12 251\nmove 13 0 0 0 0\n"
    );
    streams.take_log("tick 11 seat 1 builtin\nassign 251 4\nrefused build 251\n");
    const std::deque<lab::BrainLabLine>& twelve = streams.unit_orders(12);
    OA_CHECK(twelve.size() == 2);
    OA_CHECK(
        twelve.front().text == "move 12 1 2 3 0" && twelve.front().tick == 10 &&
        twelve.front().seat == 0 && twelve.front().kind == lab::BrainLabLineKind::order
    );
    OA_CHECK(twelve.back().text == "attack 12 251");
    const std::deque<lab::BrainLabLine>& enemy = streams.unit_orders(251);
    OA_CHECK(
        enemy.size() == 2 && enemy.front().seat == 1 &&
        enemy.back().kind == lab::BrainLabLineKind::refused
    );
    OA_CHECK(streams.unit_orders(99).empty());
    OA_CHECK((streams.ordered_units() == std::vector<uint16_t>{12, 13, 251}));
    // The console keeps the same lines.
    OA_CHECK(streams.count(0b11, lab::brain_lab_kind_bit(lab::BrainLabLineKind::order)) == 4);
    // A unit keeps its newest unit_orders_kept lines.
    std::string many = "tick 12 seat 0 brain\n";
    for (int index = 0; index < 40; ++index)
        many += "on 13 " + std::to_string(index % 2) + "\n";
    streams.take_log(many);
    const std::deque<lab::BrainLabLine>& thirteen = streams.unit_orders(13);
    OA_CHECK(thirteen.size() == lab::BrainLabStreams::unit_orders_kept);
    OA_CHECK(thirteen.back().text == "on 13 1" && thirteen.back().tick == 12);
    const uint64_t before = streams.revision();
    streams.forget_unit(13);
    OA_CHECK(streams.unit_orders(13).empty() && streams.revision() != before);
    OA_CHECK((streams.ordered_units() == std::vector<uint16_t>{12, 251}));
    streams.reset(2);
    OA_CHECK(streams.unit_orders(12).empty() && streams.ordered_units().empty());
}

/// Returns the inspector's words in English.
///
/// @return the words
lab::BrainLabInspectorWords inspector_words() {
    lab::BrainLabInspectorWords words;
    words.inspector = "Unit";
    words.close = "Close";
    words.owner = "Owner";
    words.health = "Health";
    words.built = "Built";
    words.position = "Position";
    words.stance = "Stance";
    words.flags = "Flags";
    words.orders = "Order queue";
    words.secondary = "Secondary queue";
    words.path = "Path";
    words.searching = "Searching for a route";
    words.weapons = "Weapons";
    words.reload = "Reload";
    words.target = "Target";
    words.stockpile = "Stockpile";
    words.brain_orders = "Orders given";
    words.threads = "Script threads";
    words.pieces = "Pieces";
    words.none = "None";
    words.no_script = "No script";
    words.gone = "Gone at tick {tick}";
    words.running = "Running";
    words.sleeping = "Sleeping until tick {tick}";
    words.turning = "Waiting for {piece} to turn";
    words.moving = "Waiting for {piece} to move";
    words.calling = "Waiting for a script it called";
    words.hidden = "hidden";
    words.more = "More orders not shown";
    return words;
}

void the_inspector_words_numbers_and_orders() {
    OA_CHECK(lab::brain_lab_fixed_text(0) == "0");
    OA_CHECK(lab::brain_lab_fixed_text(3 * 65536 + 32768) == "3.5");
    OA_CHECK(lab::brain_lab_fixed_text(-(12 * 65536 + 19661)) == "-12.3");
    OA_CHECK(lab::brain_lab_fixed_text(2 * 65536 - 1) == "2");
    OA_CHECK(lab::brain_lab_degrees(0) == 0);
    OA_CHECK(lab::brain_lab_degrees(16384) == 90);
    OA_CHECK(lab::brain_lab_degrees(32768) == 180);
    OA_CHECK(lab::brain_lab_degrees(65535) == 0);
    OA_CHECK(lab::brain_lab_stance_text(1, 2) == "move manoeuvre · fire at_will");
    OA_CHECK(lab::brain_lab_stance_text(0, 7) == "move hold · fire 7");
    lab::OrderRecord build;
    build.kind = "MobileBuild";
    build.build = "ARMSOLAR";
    build.parameter_2 = 3;
    build.x = 1024;
    build.z = 768;
    OA_CHECK(lab::brain_lab_order_text(build) == "MobileBuild ARMSOLAR (3) 1024, 768");
    lab::OrderRecord attack;
    attack.kind = "Attack";
    attack.target = 251;
    OA_CHECK(lab::brain_lab_order_text(attack) == "Attack #251");
    OA_CHECK(lab::brain_lab_order_text({}) == "?");
}

void the_inspector_lists_a_unit() {
    const lab::BrainLabInspectorWords words = inspector_words();
    lab::BrainLabUnit unit;
    unit.id = 12;
    unit.tick = 300;
    unit.type = "ARMCOM";
    unit.name = "Commander";
    unit.health = 2800;
    unit.max_health = 3000;
    unit.built = 100;
    unit.position = {1024, 40, 768};
    unit.heading = 16384;
    unit.flags = {"live", "armed", "active", "build stance"};
    unit.move_stance = 1;
    unit.fire_stance = 2;
    lab::OrderRecord move;
    move.kind = "Move";
    move.x = 1100;
    move.z = 800;
    unit.orders.primary = {move};
    unit.moves = true;
    unit.path = {{1050, 780}, {1100, 800}};
    unit.weapons[0].name = "ARM_DISINTEGRATOR";
    unit.weapons[0].reload = 12;
    unit.weapons[0].reload_time = 30;
    unit.weapons[0].target_unit = 251;
    unit.scripted = true;
    unit.threads = {
        {"MotionControl", lab::BrainLabThreadState::sleeping, 4, {}, 0},
        {"AimPrimary", lab::BrainLabThreadState::turning, 0, "turret", 1},
    };
    unit.pieces = {
        {"turret", {0, 3 * 65536 + 32768, 0}, {0, 16384, 0}, false},
        {"barrel", {}, {}, true},
    };
    std::deque<lab::BrainLabLine> given;
    const auto given_line = [&given](uint32_t tick, lab::BrainLabLineKind kind, std::string text) {
        lab::BrainLabLine line;
        line.number = given.size() + 1;
        line.tick = tick;
        line.kind = kind;
        line.text = std::move(text);
        given.push_back(std::move(line));
    };
    given_line(9, lab::BrainLabLineKind::order, "build 12 68 65536 0 131072");
    given.back().words = "build #12 ARMCOM: ARMSOLAR @ 1, 2";
    given_line(10, lab::BrainLabLineKind::order, "move 12 1100 0 800 0");
    given_line(11, lab::BrainLabLineKind::refused, "refused build 12");

    std::vector<lab::BrainLabRow> rows =
        lab::brain_lab_inspector_rows(unit, "1 Built-in · Hard", given, words);
    const auto at = [&](std::string_view label) {
        const auto found = std::find_if(rows.begin(), rows.end(), [&](const lab::BrainLabRow& row) {
            return row.label == label;
        });
        return static_cast<std::size_t>(found - rows.begin());
    };
    const auto value = [&](std::size_t index) {
        return index < rows.size() ? rows[index].value : std::string("(missing)");
    };
    // A part's heading: its words, and its count beside them.
    const auto heading = [&](std::string_view label, std::string_view count) {
        const auto found = std::find_if(rows.begin(), rows.end(), [&](const lab::BrainLabRow& row) {
            return row.tone == lab::BrainLabRowTone::heading && row.label == label &&
                   row.count == count;
        });
        return static_cast<std::size_t>(found - rows.begin());
    };
    OA_CHECK(rows.front().label == "Owner" && rows.front().value == "1 Built-in · Hard");
    OA_CHECK(value(at("Health")) == "2800/3000");
    OA_CHECK(at("Built") == rows.size());
    OA_CHECK(value(at("Position")) == "1024, 40, 768 · 90°");
    OA_CHECK(value(at("Stance")) == "move manoeuvre · fire at_will");
    const std::size_t flags = at("Flags");
    OA_CHECK(value(flags) == "live, armed, active");
    OA_CHECK(rows[flags + 1].label.empty() && value(flags + 1) == "build stance");
    const std::size_t orders = heading("Order queue", "1");
    OA_CHECK(rows[orders].tone == lab::BrainLabRowTone::heading);
    OA_CHECK(rows[orders + 1].label == "1" && value(orders + 1) == "Move 1100, 800");
    OA_CHECK(heading("Secondary queue", "0") == rows.size());
    const std::size_t path = heading("Path", "2");
    OA_CHECK(rows[path + 1].label == "1" && value(path + 1) == "1050, 780");
    OA_CHECK(value(at("ARM_DISINTEGRATOR")).empty());
    OA_CHECK(value(at("Reload")) == "12/30");
    OA_CHECK(value(at("Target")) == "#251");
    // The orders given, newest first.
    const std::size_t orders_given = heading("Orders given", "3");
    OA_CHECK(rows[orders_given + 1].label == "11" && value(orders_given + 1) == "refused build 12");
    OA_CHECK(rows[orders_given + 1].tone == lab::BrainLabRowTone::refused);
    OA_CHECK(rows[orders_given + 2].label == "10");
    // The unit's own number and type are left out: the title shows them.
    OA_CHECK(value(orders_given + 3) == "build: ARMSOLAR @ 1, 2");
    OA_CHECK(rows[orders_given + 3].section == lab::BrainLabSection::given);
    OA_CHECK(rows.front().section == lab::BrainLabSection::unit);
    OA_CHECK(value(at("MotionControl")) == "Sleeping until tick 304");
    OA_CHECK(value(at("AimPrimary")) == "Waiting for turret y to turn");
    OA_CHECK(heading("Script threads", "2") < heading("Pieces", "2"));
    OA_CHECK(value(at("turret")) == "0, 3.5, 0 · 0°, 90°, 0°");
    OA_CHECK(value(at("barrel")) == "0, 0, 0 · 0°, 0°, 0° · hidden");

    // Unfinished, gone, without a script, a weapon or a route.
    unit.built = 45;
    unit.gone = true;
    unit.gone_tick = 300;
    unit.scripted = false;
    unit.threads.clear();
    unit.pieces.clear();
    unit.weapons = {};
    unit.path.clear();
    unit.searching = true;
    rows = lab::brain_lab_inspector_rows(unit, "1", {}, words);
    OA_CHECK(
        rows.front().tone == lab::BrainLabRowTone::gone && rows.front().label == "Gone at tick 300"
    );
    OA_CHECK(value(at("Built")) == "45%");
    OA_CHECK(value(heading("Path", "0") + 1) == "Searching for a route");
    OA_CHECK(value(at("Weapons") + 1) == "None");
    OA_CHECK(value(heading("Orders given", "0") + 1) == "None");
    OA_CHECK(value(heading("Script threads", "0") + 1) == "No script");
    OA_CHECK(value(heading("Pieces", "0") + 1) == "None");
}

/// Returns a Lua line's pieces as ink letters, one a byte: p plain, k
/// keyword, g global, s string, n number, c comment.
std::string inks(std::string_view line, lab::LuaCarry& carry) {
    std::string letters(line.size(), '?');
    std::size_t covered = 0;
    for (const lab::LuaSpan& span : lab::lua_spans(line, carry)) {
        OA_CHECK(span.start == covered && span.length > 0);
        covered = span.start + span.length;
        constexpr std::string_view letter = "pkgsnc";
        for (std::size_t at = span.start; at < covered && at < letters.size(); ++at)
            letters[at] = letter[static_cast<std::size_t>(span.ink)];
    }
    OA_CHECK(covered == line.size());
    return letters;
}

void lua_lines_take_their_colours() {
    lab::LuaCarry carry;
    OA_CHECK(inks("local x = 1", carry) == "kkkkkpppppn");
    OA_CHECK(inks("brain.me.game(me)", carry) == "gggggpppppppppggp");
    OA_CHECK(inks("s = \"a\\\"b\" .. brain", carry) == "ppppssssssppppggggg");
    OA_CHECK(inks("n = 0x1F + 2.5e-3", carry) == "ppppnnnnpppnnnnnn");
    OA_CHECK(inks("x = 1 -- note", carry) == "ppppnpccccccc");
    OA_CHECK(carry == lab::LuaCarry{});
    // A long string and a long comment go on to the lines after them.
    OA_CHECK(inks("a = [==[one", carry) == "ppppsssssss");
    OA_CHECK(carry.open == lab::LuaInk::string && carry.level == 2);
    OA_CHECK(inks("]] still", carry) == "ssssssss");
    OA_CHECK(inks("two]==] end", carry) == "ssssssspkkk");
    OA_CHECK(carry == lab::LuaCarry{});
    OA_CHECK(inks("--[[ open", carry) == "ccccccccc");
    OA_CHECK(carry.open == lab::LuaInk::comment && carry.level == 0);
    OA_CHECK(inks("shut ]] if", carry) == "cccccccpkk");
    OA_CHECK(inks("print('it''s')", carry) == "gggggpsssssssp");
    OA_CHECK(inks("", carry).empty());
}

/// Writes a file, making its folder.
void write_file(const std::filesystem::path& file, std::string_view text) {
    std::filesystem::create_directories(file.parent_path());
    std::ofstream out(file, std::ios::binary | std::ios::trunc);
    out.write(text.data(), static_cast<std::streamsize>(text.size()));
}

/// Reads a file whole.
std::string file_text(const std::filesystem::path& file) {
    std::ifstream in(file, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

void a_brain_folder_lists_its_files() {
    namespace fs = std::filesystem;
    const fs::path scratch = oa::test::make_scratch_directory("oa-brain-lab-files");
    const fs::path brain = scratch / "scout";
    write_file(brain / "brain.lua", "return {}\n");
    write_file(brain / "oabrain.yaml", "oabrain: 1\n");
    write_file(brain / "lua" / "tasks" / "raid.lua", "return 1\n");
    write_file(brain / "nets" / "scout.oann", "\x01\x02");
    write_file(brain / "LICENSE", "MIT\n");
    write_file(brain / ".oa-origin.yaml", "oa-origin: 1\n");
    write_file(brain / ".git" / "HEAD", "ref\n");
    std::string error;
    const std::vector<std::string> files = lab::brain_lab_folder_files(brain, error);
    OA_CHECK(error.empty());
    const std::vector<std::string> wanted{
        "LICENSE", "brain.lua", "lua/tasks/raid.lua", "nets/scout.oann", "oabrain.yaml"
    };
    OA_CHECK(files == wanted);
    OA_CHECK(lab::brain_lab_text_file("brain.lua") && lab::brain_lab_text_file("LICENSE"));
    OA_CHECK(lab::brain_lab_text_file("README.MD") && lab::brain_lab_text_file("oabrain.yaml"));
    OA_CHECK(!lab::brain_lab_text_file("nets/scout.oann"));
    OA_CHECK(lab::brain_lab_folder_files(scratch / "missing", error).empty() && !error.empty());

    // What the folder holds changes when a file does.
    const lab::BrainLabFolderStamp before = lab::brain_lab_folder_stamp(brain);
    OA_CHECK(before.size() == wanted.size());
    OA_CHECK(lab::brain_lab_folder_stamp(brain) == before);
    write_file(brain / "lua" / "tasks" / "raid.lua", "return 22\n");
    OA_CHECK(lab::brain_lab_folder_stamp(brain) != before);
    std::error_code ignored;
    fs::remove_all(scratch, ignored);
}

void a_file_is_saved_and_its_syntax_checked() {
    namespace fs = std::filesystem;
    const fs::path scratch = oa::test::make_scratch_directory("oa-brain-lab-save");
    write_file(scratch / "brain.lua", "local hooks = {}\r\nreturn hooks\r\n");
    std::string error;
    std::optional<lab::BrainLabBuffer> buffer =
        lab::brain_lab_read_buffer(scratch, "brain.lua", error);
    OA_CHECK(buffer.has_value() && error.empty());
    if (!buffer)
        return;
    OA_CHECK(buffer->area.crlf && buffer->area.lines.size() == 3);
    OA_CHECK(!lab::brain_lab_changed(*buffer));
    oa::ui::kit::area_place(buffer->area, {1, 0});
    OA_CHECK(oa::ui::kit::area_type(buffer->area, "print(1)"));
    oa::ui::kit::area_break(buffer->area);
    OA_CHECK(lab::brain_lab_changed(*buffer));
    OA_CHECK(lab::brain_lab_save_buffer(scratch, *buffer, error) == lab::BrainLabSaved::saved);
    OA_CHECK(
        file_text(scratch / "brain.lua") == "local hooks = {}\r\nprint(1)\r\nreturn hooks\r\n"
    );
    OA_CHECK(!lab::brain_lab_changed(*buffer) && buffer->mistake_line == 0);

    // A mistake is saved too, and its line is kept.
    oa::ui::kit::area_place(buffer->area, {1, 0});
    OA_CHECK(oa::ui::kit::area_type(buffer->area, "local = "));
    OA_CHECK(lab::brain_lab_save_buffer(scratch, *buffer, error) == lab::BrainLabSaved::mistake);
    OA_CHECK(buffer->mistake_line == 2 && !buffer->mistake.empty());
    OA_CHECK(file_text(scratch / "brain.lua").find("local = print(1)") != std::string::npos);
    int32_t line = 0;
    std::string mistake;
    OA_CHECK(lab::brain_lab_check_lua("x.lua", "return 1\n", line, mistake) && line == 0);
    OA_CHECK(!lab::brain_lab_check_lua("x.lua", "\n\nif then\n", line, mistake) && line == 3);

    // Text that is not UTF-8, and a file that is not text, are not opened.
    write_file(scratch / "odd.lua", "\xff\xfe");
    OA_CHECK(!lab::brain_lab_read_buffer(scratch, "odd.lua", error) && !error.empty());
    write_file(scratch / "nets" / "a.oann", "x");
    OA_CHECK(!lab::brain_lab_read_buffer(scratch, "nets/a.oann", error) && !error.empty());
    OA_CHECK(!lab::brain_lab_read_buffer(scratch, "absent.lua", error) && !error.empty());

    // A file where its folder should be is not written over.
    write_file(scratch / "blocker", "x");
    lab::BrainLabBuffer lost;
    lost.path = "brain.lua";
    OA_CHECK(
        lab::brain_lab_save_buffer(scratch / "blocker", lost, error) ==
        lab::BrainLabSaved::unwritten
    );
    OA_CHECK(!error.empty() && file_text(scratch / "blocker") == "x");
    std::error_code ignored;
    fs::remove_all(scratch, ignored);
}

void a_traceback_names_its_source() {
    std::optional<lab::BrainLabSource> found =
        lab::brain_lab_source_of("lua/build.lua:42: in function 'place'");
    OA_CHECK(found && found->path == "lua/build.lua" && found->line == 42);
    found = lab::brain_lab_source_of("chatty: tick: brain.lua:12: chatty stops here");
    OA_CHECK(found && found->path == "brain.lua" && found->line == 12);
    found = lab::brain_lab_source_of("...ks/strike.lua:7: in upvalue 'go'");
    OA_CHECK(found && found->path == "ks/strike.lua" && found->line == 7);
    OA_CHECK(!lab::brain_lab_source_of("[C]: in function 'error'"));
    OA_CHECK(!lab::brain_lab_source_of("brain.lua: no line"));
    OA_CHECK(!lab::brain_lab_source_of("chatty tick 30"));
}

void an_installed_brain_is_copied_to_the_workbench() {
    namespace fs = std::filesystem;
    const fs::path scratch = oa::test::make_scratch_directory("oa-brain-lab-workbench");
    const fs::path brains = scratch / "Brains";
    write_file(brains / "scout" / "brain.lua", "return {}\n");
    write_file(brains / "scout" / "lua" / "raid.lua", "return 1\n");
    write_file(brains / "scout" / ".oa-origin.yaml", "oa-origin: 1\n");
    bool made = false;
    std::string error;
    const std::optional<fs::path> copy =
        lab::brain_lab_workbench_copy(brains, "scout", made, error);
    OA_CHECK(copy.has_value() && made && error.empty());
    if (!copy)
        return;
    OA_CHECK(*copy == brains / "Workbench" / "scout");
    OA_CHECK(file_text(*copy / "lua" / "raid.lua") == "return 1\n");
    OA_CHECK(!fs::exists(*copy / ".oa-origin.yaml"));
    OA_CHECK(!fs::exists(brains / "Workbench" / ".scout.copying"));
    // A copy that is there keeps its changes; the installed brain keeps its own.
    write_file(*copy / "brain.lua", "return { changed = true }\n");
    OA_CHECK(lab::brain_lab_workbench_copy(brains, "scout", made, error) == copy && !made);
    OA_CHECK(file_text(*copy / "brain.lua") == "return { changed = true }\n");
    OA_CHECK(file_text(brains / "scout" / "brain.lua") == "return {}\n");
    OA_CHECK(!lab::brain_lab_workbench_copy(brains, "absent", made, error) && !error.empty());
    std::error_code ignored;
    fs::remove_all(scratch, ignored);
}

/// A Workbench copy of a stale installed Classic is the shipped package's
/// files, and a second call keeps the copy that is already there.
void a_stale_classic_workbench_copy_is_the_shipped_package() {
    namespace fs = std::filesystem;
    const fs::path scratch = oa::test::make_scratch_directory("oa-brain-lab-classic-package");
    const fs::path brains = scratch / "Brains";
    write_file(brains / "classic" / "lua" / "profile.lua", "stale\n");
    write_file(brains / "classic" / ".oa-origin.yaml", "oa-origin: 1\n");
    const std::string manifest = "oabrain: 1\nid: classic\n";
    const std::string profile = "return { shipped = true }\n";
    std::vector<std::pair<std::string, std::vector<uint8_t>>> package;
    const auto hold = [&](std::string path, std::string_view text) {
        package.emplace_back(std::move(path), std::vector<uint8_t>(text.begin(), text.end()));
    };
    hold("oabrain.yaml", manifest);
    hold("lua/profile.lua", profile);
    bool made = false;
    std::string error;
    const lab::BrainLabFileWords words{};
    const std::optional<fs::path> copy =
        lab::brain_lab_workbench_copy(brains, "classic", made, error, words, &package);
    OA_CHECK(copy.has_value() && made && error.empty());
    if (!copy)
        return;
    OA_CHECK(*copy == brains / "Workbench" / "classic");
    OA_CHECK(file_text(*copy / "oabrain.yaml") == manifest);
    OA_CHECK(file_text(*copy / "lua" / "profile.lua") == profile);
    OA_CHECK(!fs::exists(*copy / ".oa-origin.yaml"));
    OA_CHECK(file_text(brains / "classic" / "lua" / "profile.lua") == "stale\n");
    write_file(*copy / "lua" / "profile.lua", "kept\n");
    const std::optional<fs::path> again =
        lab::brain_lab_workbench_copy(brains, "classic", made, error, words, &package);
    OA_CHECK(again == copy);
    OA_CHECK(!made);
    OA_CHECK(file_text(*copy / "lua" / "profile.lua") == "kept\n");
    OA_CHECK(file_text(brains / "classic" / "lua" / "profile.lua") == "stale\n");
    std::error_code ignored;
    fs::remove_all(scratch, ignored);
}

void the_editor_opens_finds_and_reads_changes() {
    namespace fs = std::filesystem;
    const fs::path scratch = oa::test::make_scratch_directory("oa-brain-lab-editor");
    write_file(scratch / "brain.lua", "local Tick = 0\nfunction tick() return Tick end\n");
    write_file(scratch / "lua" / "aaa.lua", "return 'aaa'\n");
    lab::BrainLabEditor editor;
    std::string error;
    OA_CHECK(lab::brain_lab_open_folder(editor, scratch, error) && error.empty());
    const lab::BrainLabBuffer* shown = lab::brain_lab_current(editor);
    OA_CHECK(shown != nullptr && shown->path == "brain.lua");
    OA_CHECK(editor.files.size() == 2 && !editor.stamp.empty());

    // Find goes forward from the caret, round the end, and back.
    editor.find = "tick";
    OA_CHECK(lab::brain_lab_find(editor, true));
    shown = lab::brain_lab_current(editor);
    OA_CHECK(shown->area.caret == (oa::ui::kit::AreaPlace{0, 6}));
    OA_CHECK(lab::brain_lab_find(editor, true));
    OA_CHECK(shown->area.caret == (oa::ui::kit::AreaPlace{1, 9}));
    OA_CHECK(lab::brain_lab_find(editor, true));
    OA_CHECK(shown->area.caret == (oa::ui::kit::AreaPlace{1, 23}));
    OA_CHECK(lab::brain_lab_find(editor, false));
    OA_CHECK(shown->area.caret == (oa::ui::kit::AreaPlace{1, 9}));
    editor.find = "absent";
    OA_CHECK(!lab::brain_lab_find(editor, true));

    // A file opens once; a changed file is read again unless it has changes.
    OA_CHECK(lab::brain_lab_open_file(editor, "lua/aaa.lua", error));
    OA_CHECK(lab::brain_lab_open_file(editor, "brain.lua", error) && editor.buffers.size() == 2);
    write_file(scratch / "lua" / "aaa.lua", "return 'bbb'\n");
    OA_CHECK(lab::brain_lab_read_changed(editor).empty());
    OA_CHECK(editor.buffers[1].area.lines[0] == "return 'bbb'");
    OA_CHECK(oa::ui::kit::area_type(editor.buffers[0].area, "-- mine\n") == false);
    OA_CHECK(oa::ui::kit::area_type(editor.buffers[0].area, "-- mine "));
    write_file(scratch / "brain.lua", "return 2\n");
    const std::vector<std::string> kept = lab::brain_lab_read_changed(editor);
    OA_CHECK(kept.size() == 1 && kept[0] == "brain.lua");
    OA_CHECK(editor.buffers[0].area.lines[1].find("-- mine") != std::string::npos);
    OA_CHECK(!lab::brain_lab_open_file(editor, "absent.lua", error) && !error.empty());
    std::error_code ignored;
    fs::remove_all(scratch, ignored);
}

/// A Lua text whose every kind of block folds, as lines.
std::vector<std::string> folding_lines() {
    return {
        "local hooks = {}",                    // 0
        "--[[ a long",                         // 1
        "comment ]]",                          // 2
        "local text = [==[",                   // 3
        "two ]] lines ]==]",                   // 4
        "function hooks.onTick(tick)",         // 5
        "  if tick > 1 then",                  // 6
        "    print(\"end\") -- end in a note", // 7
        "  elseif tick == 0 then",             // 8
        "    for i = 1, 2 do",                 // 9
        "      local t = { a = 1,",            // 10
        "        b = { 2 } }",                 // 11
        "    end",                             // 12
        "  else",                              // 13
        "    while true do break end",         // 14
        "    repeat",                          // 15
        "      local end_turn = t.end_ok",     // 16
        "    until end_turn",                  // 17
        "  end",                               // 18
        "  do",                                // 19
        "    local x = 'do end'",              // 20
        "  end",                               // 21
        "end",                                 // 22
        "return hooks",                        // 23
    };
}

void lua_blocks_fold() {
    using Kind = lab::LuaFoldKind;
    const std::vector<std::string> lines = folding_lines();
    const std::vector<lab::LuaFold> folds = lab::lua_folds(lines);
    const std::vector<lab::LuaFold> wanted{
        {1, 2, Kind::comment},
        {3, 4, Kind::string},
        {5, 22, Kind::function},
        {6, 18, Kind::branch},
        {8, 12, Kind::arm},
        {9, 12, Kind::loop},
        {10, 11, Kind::table},
        {13, 17, Kind::arm},
        {15, 17, Kind::repeat},
        {19, 21, Kind::block},
    };
    OA_CHECK(folds == wanted);
    if (folds != wanted)
        for (const lab::LuaFold& fold : folds)
            std::fprintf(
                stderr, "fold %zu-%zu kind %d\n", fold.first, fold.last, static_cast<int>(fold.kind)
            );

    // A block may close on the line another opens; on one line the one
    // that closes last folds.
    const std::vector<std::string> calls{
        "call(function()", "  return {", "  }", "end, {", "  x = 1 })"
    };
    const std::vector<lab::LuaFold> nested{
        {0, 3, Kind::function}, {1, 2, Kind::table}, {3, 4, Kind::table}
    };
    OA_CHECK(lab::lua_folds(calls) == nested);
    const std::vector<std::string> same_line{"local t = { f = function()", "  return 1", "end }"};
    OA_CHECK(lab::lua_folds(same_line) == (std::vector<lab::LuaFold>{{0, 2, Kind::function}}));

    // A block left open, or closed by the wrong word, does not fold; the
    // blocks inside it do. One line folds nothing.
    const std::vector<std::string> open{"function a()", "  if x then", "    y()", "  end"};
    OA_CHECK(lab::lua_folds(open) == (std::vector<lab::LuaFold>{{1, 3, Kind::branch}}));
    const std::vector<std::string> wrong{"local t = {", "  1,", "end", "x = 2"};
    OA_CHECK(lab::lua_folds(wrong).empty());
    const std::vector<std::string> one{"if a then b() end", "for i = 1, 2 do f(i) end"};
    OA_CHECK(lab::lua_folds(one).empty());
    // Strings and comments hide their words; a field named like a keyword is a field.
    const std::vector<std::string> hidden{
        "local s = \"function (\" .. 'if'", "x.repeat_count = 1 -- do", "local y = {", "}"
    };
    OA_CHECK(lab::lua_folds(hidden) == (std::vector<lab::LuaFold>{{2, 3, Kind::table}}));
}

/// A buffer of folding_lines, as brain.lua.
lab::BrainLabBuffer folding_buffer() {
    lab::BrainLabBuffer buffer;
    buffer.path = "brain.lua";
    std::string text;
    for (const std::string& line : folding_lines())
        text += line + "\n";
    buffer.area = oa::ui::kit::text_area(text);
    buffer.saved = text;
    lab::brain_lab_refold(buffer, buffer.area.lines);
    return buffer;
}

void folded_blocks_show_as_one_line() {
    lab::BrainLabBuffer buffer = folding_buffer();
    OA_CHECK(buffer.folds.size() == 10);
    // The innermost block holding a line folds; folding again folds the
    // block round it.
    OA_CHECK(lab::brain_lab_fold(buffer, 7));
    OA_CHECK(buffer.folded == (std::vector<std::size_t>{6}));
    OA_CHECK(lab::brain_lab_folded(buffer, 6) && !lab::brain_lab_hidden(buffer, 6));
    OA_CHECK(lab::brain_lab_hidden(buffer, 7) && lab::brain_lab_hidden(buffer, 18));
    OA_CHECK(!lab::brain_lab_hidden(buffer, 19));
    OA_CHECK(lab::brain_lab_shown_line(buffer, 10) == 6);
    OA_CHECK(lab::brain_lab_step_shown(buffer, 6, 1, true) == 19);
    OA_CHECK(lab::brain_lab_step_shown(buffer, 19, 1, false) == 6);
    OA_CHECK(lab::brain_lab_step_shown(buffer, 22, 5, true) == 24);
    OA_CHECK(lab::brain_lab_shown_count(buffer) == 25 - 12);
    OA_CHECK(lab::brain_lab_shown_index(buffer, 19) == 7);
    OA_CHECK(lab::brain_lab_shown_index(buffer, 12) == 6);
    const std::vector<std::size_t> shown = lab::brain_lab_shown_lines(buffer, 9);
    OA_CHECK(shown == (std::vector<std::size_t>{0, 1, 2, 3, 4, 5, 6, 19, 20}));
    OA_CHECK(lab::brain_lab_fold(buffer, 6));
    OA_CHECK(buffer.folded == (std::vector<std::size_t>{5, 6}));
    OA_CHECK(lab::brain_lab_shown_line(buffer, 10) == 5);
    // Unfolding opens the block on the line; unfold all opens every one.
    OA_CHECK(lab::brain_lab_unfold(buffer, 5) && !lab::brain_lab_unfold(buffer, 5));
    OA_CHECK(buffer.folded == (std::vector<std::size_t>{6}));
    OA_CHECK(lab::brain_lab_unfold_all(buffer) && buffer.folded.empty());
    OA_CHECK(!lab::brain_lab_fold(buffer, 0) && !lab::brain_lab_fold(buffer, 23));
    // A caret the fold hides goes to its first line; showing a line opens
    // the blocks that hide it.
    oa::ui::kit::area_place(buffer.area, {11, 4});
    OA_CHECK(lab::brain_lab_fold(buffer, 11) && buffer.folded == (std::vector<std::size_t>{10}));
    OA_CHECK(buffer.area.caret.line == 10);
    OA_CHECK(lab::brain_lab_fold(buffer, 10) && buffer.area.caret.line == 9);
    OA_CHECK(lab::brain_lab_fold(buffer, 9) && lab::brain_lab_fold(buffer, 8));
    OA_CHECK(buffer.folded == (std::vector<std::size_t>{6, 8, 9, 10}));
    OA_CHECK(lab::brain_lab_reveal(buffer, 11) && buffer.folded.empty());
    // The scroll counts a folded block as one line.
    OA_CHECK(lab::brain_lab_fold(buffer, 7));
    buffer.area.top = 0;
    lab::brain_lab_scroll_lines(buffer, -100, 5);
    OA_CHECK(buffer.area.top == 20);
    lab::brain_lab_scroll_lines(buffer, 2, 5);
    OA_CHECK(buffer.area.top == 6);
    oa::ui::kit::area_place(buffer.area, {22, 0});
    buffer.area.top = 0;
    lab::brain_lab_show_caret(buffer, 4);
    OA_CHECK(buffer.area.top == 19);
    lab::brain_lab_centre_line(buffer, 12, 4);
    OA_CHECK(buffer.folded.empty() && buffer.area.top == 10);
}

void folds_follow_their_lines() {
    lab::BrainLabBuffer buffer = folding_buffer();
    OA_CHECK(lab::brain_lab_fold(buffer, 7) && lab::brain_lab_fold(buffer, 20));
    OA_CHECK(buffer.folded == (std::vector<std::size_t>{6, 19}));
    // Lines added above move the folds; the blocks stay folded.
    std::vector<std::string> before = buffer.area.lines;
    buffer.area.lines.insert(buffer.area.lines.begin() + 1, {"-- one", "-- two"});
    lab::brain_lab_refold(buffer, before);
    OA_CHECK(buffer.folded == (std::vector<std::size_t>{8, 21}));
    // A first line edited where it was keeps its fold.
    before = buffer.area.lines;
    buffer.area.lines[8] = "  if tick > 2 then";
    lab::brain_lab_refold(buffer, before);
    OA_CHECK(buffer.folded == (std::vector<std::size_t>{8, 21}));
    // Lines changed round a folded block's line find it by its words.
    before = buffer.area.lines;
    buffer.area.lines.erase(buffer.area.lines.begin() + 1, buffer.area.lines.begin() + 3);
    buffer.area.lines[22] = "  end -- the do";
    lab::brain_lab_refold(buffer, before);
    OA_CHECK(buffer.folded == (std::vector<std::size_t>{6, 19}));
    // A block whose opening word is gone unfolds.
    before = buffer.area.lines;
    buffer.area.lines[19] = "  local z = 1";
    lab::brain_lab_refold(buffer, before);
    OA_CHECK(buffer.folded == (std::vector<std::size_t>{6}));
    // A file that is not Lua has no blocks.
    lab::BrainLabBuffer notes;
    notes.path = "notes.md";
    notes.area = oa::ui::kit::text_area("function x()\nend\n");
    lab::brain_lab_refold(notes, notes.area.lines);
    OA_CHECK(notes.folds.empty());
}

/// An editor showing folding_buffer, with ten rows.
lab::BrainLabEditor folding_editor() {
    lab::BrainLabEditor editor;
    editor.shown = true;
    editor.rows = 10;
    editor.files = {"brain.lua"};
    editor.buffers.push_back(folding_buffer());
    return editor;
}

void the_editor_takes_keys_only_while_it_has_them() {
    using Key = lab::BrainLabKey;
    using Answer = lab::BrainLabKeyAnswer;
    lab::BrainLabEditor editor = folding_editor();
    lab::BrainLabBuffer& buffer = editor.buffers[0];
    // Opened, the editor leaves the keys to the match: E and R, Escape and
    // the arrows pass, and typed text is not taken.
    OA_CHECK(lab::brain_lab_take_key(editor, Key::typed, false) == Answer::passed);
    OA_CHECK(lab::brain_lab_take_key(editor, Key::escape, false) == Answer::passed);
    OA_CHECK(lab::brain_lab_take_key(editor, Key::down, false) == Answer::passed);
    OA_CHECK(!lab::brain_lab_type(editor, "r"));
    OA_CHECK(buffer.area.lines[0] == "local hooks = {}" && !lab::brain_lab_changed(buffer));
    // The fold keys act on the file shown whoever has the keys.
    oa::ui::kit::area_place(buffer.area, {7, 0});
    OA_CHECK(lab::brain_lab_take_key(editor, Key::fold, false) == Answer::taken);
    OA_CHECK(buffer.folded == (std::vector<std::size_t>{6}) && buffer.area.caret.line == 6);
    OA_CHECK(lab::brain_lab_take_key(editor, Key::unfold, false) == Answer::taken);
    OA_CHECK(buffer.folded.empty());
    // Given the keys, the text takes typing; Escape gives them back.
    editor.focused = true;
    OA_CHECK(lab::brain_lab_take_key(editor, Key::typed, false) == Answer::taken);
    OA_CHECK(lab::brain_lab_type(editor, "r"));
    OA_CHECK(buffer.area.lines[6] == "r  if tick > 1 then" && lab::brain_lab_changed(buffer));
    OA_CHECK(lab::brain_lab_take_key(editor, Key::backspace, false) == Answer::taken);
    OA_CHECK(!lab::brain_lab_changed(buffer));
    OA_CHECK(lab::brain_lab_take_key(editor, Key::save, false) == Answer::save);
    OA_CHECK(lab::brain_lab_take_key(editor, Key::paste, false) == Answer::paste);
    OA_CHECK(lab::brain_lab_take_key(editor, Key::passed, false) == Answer::passed);
    OA_CHECK(lab::brain_lab_take_key(editor, Key::escape, false) == Answer::taken);
    OA_CHECK(!editor.focused && !editor.find_focused);
    OA_CHECK(lab::brain_lab_take_key(editor, Key::typed, false) == Answer::passed);
    // A closed editor takes nothing.
    editor.shown = false;
    OA_CHECK(lab::brain_lab_take_key(editor, Key::fold, false) == Answer::passed);
}

void the_caret_steps_over_folds_and_edits_open_them() {
    using Key = lab::BrainLabKey;
    lab::BrainLabEditor editor = folding_editor();
    lab::BrainLabBuffer& buffer = editor.buffers[0];
    editor.focused = true;
    OA_CHECK(lab::brain_lab_fold(buffer, 7));
    // Down and Up step over the folded block as over one line.
    oa::ui::kit::area_place(buffer.area, {6, 4});
    std::ignore = lab::brain_lab_take_key(editor, Key::down, false);
    OA_CHECK(buffer.area.caret.line == 19 && buffer.area.caret.column == 4);
    std::ignore = lab::brain_lab_take_key(editor, Key::up, false);
    OA_CHECK(buffer.area.caret.line == 6 && buffer.area.caret.column == 4);
    // Right at a folded line's end goes on past the block, Left comes back.
    std::ignore = lab::brain_lab_take_key(editor, Key::end, false);
    std::ignore = lab::brain_lab_take_key(editor, Key::right, false);
    OA_CHECK(buffer.area.caret == (oa::ui::kit::AreaPlace{19, 0}));
    std::ignore = lab::brain_lab_take_key(editor, Key::left, false);
    OA_CHECK(buffer.area.caret == (oa::ui::kit::AreaPlace{6, buffer.area.lines[6].size()}));
    OA_CHECK(buffer.folded == (std::vector<std::size_t>{6}));
    // The page keys count shown lines: nine rows less one.
    oa::ui::kit::area_place(buffer.area, {0, 0});
    std::ignore = lab::brain_lab_take_key(editor, Key::page_down, false);
    OA_CHECK(buffer.area.caret.line == 21);
    // Enter at a folded line's end opens it, keeping the folds after.
    oa::ui::kit::area_place(buffer.area, {6, buffer.area.lines[6].size()});
    std::ignore = lab::brain_lab_take_key(editor, Key::enter, false);
    OA_CHECK(buffer.area.caret.line == 7 && buffer.folded.empty());
    OA_CHECK(lab::brain_lab_fold(buffer, 20) && buffer.folded == (std::vector<std::size_t>{20}));
    // Backspace at the start of the line after a fold opens it before joining.
    oa::ui::kit::area_place(buffer.area, {23, 0});
    std::ignore = lab::brain_lab_take_key(editor, Key::backspace, false);
    OA_CHECK(buffer.folded.empty() && buffer.area.lines[22] == "  endend");
    // Typing on a folded block's first line keeps it folded.
    OA_CHECK(lab::brain_lab_fold(buffer, 10));
    const std::size_t folded = buffer.folded.front();
    oa::ui::kit::area_place(buffer.area, {folded, 0});
    OA_CHECK(lab::brain_lab_type(editor, "x"));
    OA_CHECK(buffer.folded == (std::vector<std::size_t>{folded}));
}

void find_scrolls_to_and_marks_what_it_finds() {
    using Key = lab::BrainLabKey;
    lab::BrainLabEditor editor = folding_editor();
    editor.rows = 5;
    lab::BrainLabBuffer& buffer = editor.buffers[0];
    OA_CHECK(lab::brain_lab_fold(buffer, 16));
    OA_CHECK(buffer.folded == (std::vector<std::size_t>{15}));
    // Ctrl+F gives the find field the keys; typing fills it.
    editor.focused = true;
    OA_CHECK(lab::brain_lab_take_key(editor, Key::find, false) == lab::BrainLabKeyAnswer::taken);
    OA_CHECK(editor.find_focused && !editor.focused);
    OA_CHECK(lab::brain_lab_type(editor, "end_ok"));
    OA_CHECK(editor.find == "end_ok" && buffer.area.lines[0] == "local hooks = {}");
    // Enter in the field finds, opens the fold that holds the words,
    // marks them and scrolls them into view.
    OA_CHECK(lab::brain_lab_take_key(editor, Key::enter, false) == lab::BrainLabKeyAnswer::taken);
    OA_CHECK(buffer.area.caret.line == 16 && buffer.folded.empty());
    OA_CHECK(buffer.found && buffer.found->line == 16 && buffer.found_bytes == 6);
    OA_CHECK(buffer.area.top <= 16 && buffer.area.top + 5 > 16);
    // Shift+F3 finds backward; a change of the words drops the mark.
    OA_CHECK(
        lab::brain_lab_take_key(editor, Key::backspace, false) == lab::BrainLabKeyAnswer::taken
    );
    OA_CHECK(editor.find == "end_o" && !buffer.found);
    std::ignore = lab::brain_lab_take_key(editor, Key::find_again, true);
    OA_CHECK(buffer.found && buffer.found->line == 16);
    // Escape gives the keys back to the match.
    OA_CHECK(lab::brain_lab_take_key(editor, Key::escape, false) == lab::BrainLabKeyAnswer::taken);
    OA_CHECK(!editor.find_focused && !editor.focused);
    OA_CHECK(lab::brain_lab_take_key(editor, Key::save, false) == lab::BrainLabKeyAnswer::passed);
    // A line opened before the panel lays the lines out goes to the middle
    // once it has.
    editor.rows = 0;
    oa::ui::kit::area_place(buffer.area, {20, 0});
    buffer.area.top = 0;
    lab::brain_lab_centre_caret(editor);
    OA_CHECK(editor.centre_due && buffer.area.top == 0);
    editor.rows = 6;
    lab::brain_lab_centre_caret(editor);
    OA_CHECK(!editor.centre_due && buffer.area.top == 17);
}

void pause_lines_are_read() {
    lab::BrainLabPause pause;
    OA_CHECK(lab::brain_lab_debug_pause("debug pause brain.lua:12", pause));
    OA_CHECK(pause.path == "brain.lua" && pause.line == 12 && pause.message.empty());
    OA_CHECK(lab::brain_lab_debug_pause("debug pause lua/my raid.lua:3 seen: 2 at 4:5", pause));
    OA_CHECK(
        pause.path == "lua/my raid.lua" && pause.line == 3 && pause.message == "seen: 2 at 4:5"
    );
    OA_CHECK(lab::brain_lab_debug_pause("debug pause ?:0", pause));
    OA_CHECK(pause.path == "?" && pause.line == 0);
    for (const std::string_view refused :
         {"debug pause",
          "debug pause brain.lua",
          "debug pause :3",
          "debug pause a.lua:x",
          "debug circle seat 1 2 3",
          "pause brain.lua:3"})
        OA_CHECK(!lab::brain_lab_debug_pause(refused, pause));
    uint32_t dropped = 0;
    OA_CHECK(
        lab::brain_lab_debug_pauses_dropped("debug pauses dropped 7", dropped) && dropped == 7
    );
    OA_CHECK(!lab::brain_lab_debug_pauses_dropped("debug dropped 7", dropped));
    lab::BrainLabShape shape;
    OA_CHECK(!lab::brain_lab_debug_shape("debug pause brain.lua:12", shape));

    // The streams keep each call with its seat and tick until they are
    // taken, and the console has its line among the debug lines.
    lab::BrainLabStreams streams;
    streams.reset(2);
    streams.take_log(
        "tick 40 seat 1 brain\ndebug pause brain.lua:12 first\ndebug pause lua/b.lua:3\n"
        "debug pauses dropped 2\n"
    );
    uint32_t left_out = 0;
    std::vector<lab::BrainLabPause> taken = streams.take_pauses(left_out);
    OA_CHECK(taken.size() == 2 && left_out == 2);
    OA_CHECK(taken[0].seat == 1 && taken[0].tick == 40 && taken[0].message == "first");
    OA_CHECK(taken[1].path == "lua/b.lua" && taken[1].line == 3);
    OA_CHECK(streams.take_pauses(left_out).empty() && left_out == 0);
    const std::vector<const lab::BrainLabLine*> lines =
        streams.lines(0b10, lab::brain_lab_kind_bit(lab::BrainLabLineKind::debug), 0, 10);
    OA_CHECK(lines.size() == 3 && lines[0]->text == "debug pause brain.lua:12 first");
    OA_CHECK(!streams.drawing(1).drawn || streams.drawing(1).shapes.empty());
    // A turn's calls past what the streams keep are counted.
    std::string many = "tick 41 seat 0 brain\n";
    for (std::size_t index = 0; index < lab::BrainLabStreams::pauses_kept + 3; ++index)
        many += "debug pause brain.lua:1\n";
    streams.take_log(many);
    taken = streams.take_pauses(left_out);
    OA_CHECK(taken.size() == lab::BrainLabStreams::pauses_kept && left_out == 3);

    // The pauses take rows over the editor's text: four at most, half the rows at most.
    lab::BrainLabEditor editor;
    editor.rows = 10;
    OA_CHECK(
        lab::brain_lab_listed_rows_shown(editor) == 0 && lab::brain_lab_text_rows(editor) == 10
    );
    editor.pauses.resize(2);
    OA_CHECK(
        lab::brain_lab_listed_rows_shown(editor) == 2 && lab::brain_lab_text_rows(editor) == 8
    );
    editor.pauses_dropped = 9;
    OA_CHECK(lab::brain_lab_listed_rows_shown(editor) == 3);
    editor.pauses.resize(6);
    OA_CHECK(lab::brain_lab_listed_rows_shown(editor) == 4);
    editor.rows = 5;
    OA_CHECK(
        lab::brain_lab_listed_rows_shown(editor) == 2 && lab::brain_lab_text_rows(editor) == 3
    );
}

// An error that suspended a brain: the console keeps it as a stop's lines
// with a suspend's mark, the seat bar marks it until a choice, and the list
// over the editor's text holds the error, its traceback's places and the
// pauses, at most eight rows and half the rows.
void suspends_are_listed_and_marked() {
    lab::BrainLabStreams streams;
    streams.reset(2);
    const std::string traceback = "stack traceback:\n\tbrain.lua:14: in field 'onTick'\n"
                                  "\tlua/raid.lua:3: in function <lua/raid.lua:1>\n";
    streams.take_suspend(
        0, 40, "erring: tick: brain.lua:14: attempt to index a nil value", traceback
    );
    const auto stop_bit = lab::brain_lab_kind_bit(lab::BrainLabLineKind::stop);
    std::vector<const lab::BrainLabLine*> lines = streams.lines(0b01, stop_bit, 0, 10);
    OA_CHECK(lines.size() == 4 && !lines[0]->traceback && lines[1]->traceback);
    OA_CHECK(lines[2]->text == "brain.lua:14: in field 'onTick'");
    OA_CHECK(streams.totals(0).suspended && !streams.totals(0).stopped);
    OA_CHECK(
        !streams.marks().empty() && streams.marks().back().kind == lab::BrainLabMarkKind::suspend &&
        streams.marks().back().tick == 40
    );
    // Continued: a section line, and the seat bar's mark goes.
    streams.take_continue(0, 40, "Continued at tick 40.");
    OA_CHECK(!streams.totals(0).suspended && !streams.totals(0).stopped);
    lines = streams.lines(0b01, lab::brain_lab_kind_bit(lab::BrainLabLineKind::section), 0, 1);
    OA_CHECK(lines.size() == 1 && lines[0]->text == "Continued at tick 40.");
    // Suspended again and handed to the engine: the stop's mark and the
    // seat bar's stop, and no stop lines again.
    streams.take_suspend(0, 70, "erring: tick: brain.lua:14: boom", "");
    const std::size_t before = streams.count(0b01, stop_bit);
    streams.take_stop(0, 70, "erring: tick: brain.lua:14: boom", "", false);
    OA_CHECK(streams.count(0b01, stop_bit) == before);
    OA_CHECK(streams.totals(0).stopped && !streams.totals(0).suspended);
    OA_CHECK(streams.marks().back().kind == lab::BrainLabMarkKind::stop);
    // A reload that seats new code ends a suspend; one that does not, leaves it.
    streams.take_suspend(1, 90, "other: tick: brain.lua:2: boom", "");
    streams.take_reload(1, 90, "Not reloaded at tick 90: broken", false);
    OA_CHECK(streams.totals(1).suspended);
    streams.take_reload(1, 90, "Reloaded at tick 90.", true);
    OA_CHECK(!streams.totals(1).suspended);

    // The list: each error, the places of its traceback, then each pause.
    lab::BrainLabEditor editor;
    editor.rows = 30;
    lab::BrainLabSuspend error;
    error.seat = 0;
    error.tick = 40;
    error.path = "brain.lua";
    error.line = 14;
    error.message = "attempt to index a nil value";
    error.traceback = traceback;
    editor.errors.push_back(error);
    lab::BrainLabPause pause;
    pause.seat = 1;
    pause.path = "brain.lua";
    pause.line = 4;
    editor.pauses.push_back(pause);
    const std::vector<lab::BrainLabListed> listed = lab::brain_lab_listed(editor);
    OA_CHECK(listed.size() == 4);
    OA_CHECK(
        listed[0].kind == lab::BrainLabListedKind::error && listed[0].path == "brain.lua" &&
        listed[0].line == 14 && listed[0].text == "attempt to index a nil value"
    );
    OA_CHECK(
        listed[1].kind == lab::BrainLabListedKind::traceback && listed[1].index == 0 &&
        listed[1].path == "brain.lua" && listed[1].line == 14 &&
        listed[1].text == "brain.lua:14: in field 'onTick'"
    );
    OA_CHECK(
        listed[2].kind == lab::BrainLabListedKind::traceback && listed[2].path == "lua/raid.lua" &&
        listed[2].line == 3
    );
    OA_CHECK(listed[3].kind == lab::BrainLabListedKind::pause && listed[3].seat == 1);
    OA_CHECK(
        lab::brain_lab_listed_rows_shown(editor) == 4 && lab::brain_lab_text_rows(editor) == 26
    );
    // A second error, with its traceback: eight rows at most, half the rows at most.
    error.seat = 1;
    editor.errors.push_back(error);
    editor.errors.push_back(error);
    OA_CHECK(lab::brain_lab_listed(editor).size() == 10);
    OA_CHECK(lab::brain_lab_listed_rows_shown(editor) == lab::brain_lab_error_rows);
    editor.rows = 10;
    OA_CHECK(
        lab::brain_lab_listed_rows_shown(editor) == 5 && lab::brain_lab_text_rows(editor) == 5
    );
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
    words.kinds = {
        "Prints", "Calls", "Orders", "Refused", "Sections", "Random draws", "Stops", "Debug"
    };
    words.all_seats = "All seats";
    words.pause = "Pause";
    words.resume = "Resume";
    words.step = "Step";
    words.run_to = "Run to tick";
    words.run = "Go";
    words.inspector = inspector_words();
    words.editor = "Editor";
    words.save = "Save";
    words.find = "Find";
    words.previous = "Previous";
    words.next = "Next";
    words.no_file = "No file is open.";
    words.reload = "Reload brain";
    words.ignore_pauses = "Ignore pauses";
    words.editor_typing = "Typing: Esc gives the keys back";
    words.editor_click = "Click in the text to type";
    words.more_pauses = "{count} more pauses";
    words.stop_on_errors = "Stop on errors";
    words.reload_continue = "Reload and continue";
    words.continue_on = "Continue";
    words.engine_plays = "Let the engine play";
    words.seat_suspended = "Seat {number} is suspended";
    words.more_listed = "{count} more: see the console";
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
            OA_CHECK(laid.kind_filters.size() == lab::brain_lab_line_kinds);
            OA_CHECK(laid.kind_filters[7].width > 0);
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
            // Stop on errors sits on the clock strip beside Ignore pauses.
            OA_CHECK(
                laid.stop_on_errors.width > 0 &&
                oa::ui::kit::hit(
                    laid.list, {laid.stop_on_errors.x + 2, laid.stop_on_errors.y + 2}
                ) == panels::stop_on_errors_box
            );

            // The unit inspector takes a column at the right under the seat
            // bar: down to the bottom beside a narrower dock where the dock
            // keeps its least width, and above the dock on the smallest.
            OA_CHECK(laid.inspector.width == 0);
            const panels::Layout inspecting = panels::lay_out(size, seats, words, nullptr, true);
            controls_fit(inspecting, name);
            const oa::ui::kit::Rect& column = inspecting.inspector;
            OA_CHECK(column.width >= panels::least_inspector && column.width <= size.x / 2);
            OA_CHECK(column.x + column.width == laid.seat_bar.x + laid.seat_bar.width);
            OA_CHECK(column.y > laid.seat_bar.y + laid.seat_bar.height);
            OA_CHECK(inspecting.inspector_row_count >= 3);
            OA_CHECK(
                inspecting.seat_bar.height == laid.seat_bar.height &&
                inspecting.dock.y == laid.dock.y && inspecting.dock.height == laid.dock.height
            );
            const bool tall = size.x > 512;
            if (tall) {
                OA_CHECK(column.y + column.height == laid.dock.y + laid.dock.height);
                OA_CHECK(inspecting.dock.x + inspecting.dock.width + panels::margin == column.x);
                OA_CHECK(inspecting.dock.width >= panels::least_dock_width);
                OA_CHECK(inspecting.console.width < laid.console.width);
                OA_CHECK(inspecting.line_rows >= 3);
            } else {
                OA_CHECK(column.y + column.height < laid.dock.y);
                OA_CHECK(
                    inspecting.console.x == laid.console.x &&
                    inspecting.console.width == laid.console.width &&
                    inspecting.timeline.width == laid.timeline.width
                );
            }
            const oa::ui::kit::Point inside{column.x + 2, column.y + 2};
            OA_CHECK(panels::covers(inspecting, inside) && !panels::covers(laid, inside));
            OA_CHECK(
                oa::ui::kit::hit(
                    inspecting.list,
                    {inspecting.inspector_close.x + 2, inspecting.inspector_close.y + 2}
                ) == panels::inspector_close
            );
            // Its title bar moves it; its rows are no control of their own.
            OA_CHECK(
                oa::ui::kit::hit(
                    inspecting.list,
                    {inspecting.inspector_title.x + 12, inspecting.inspector_title.y + 4}
                ) == panels::inspector_area
            );
            OA_CHECK(
                oa::ui::kit::hit(
                    inspecting.list,
                    {inspecting.inspector_rows.x + 2, inspecting.inspector_rows.y + 2}
                ) == oa::ui::kit::no_control
            );
            OA_CHECK(
                panels::docked_inspector(inspecting).x == column.x &&
                panels::docked_inspector(inspecting).width == column.width
            );

            // The editor takes what lies between the seat bar and the dock,
            // left of the inspector, with room for its lines.
            OA_CHECK(laid.editor.width == 0 && laid.editor_open.width > 0);
            OA_CHECK(
                oa::ui::kit::hit(laid.list, {laid.reload.x + 2, laid.reload.y + 2}) ==
                panels::reload_button
            );
            for (const bool beside : {false, true}) {
                const panels::Layout editing =
                    panels::lay_out(size, seats, words, nullptr, beside, true);
                controls_fit(editing, name);
                const oa::ui::kit::Rect& panel = editing.editor;
                OA_CHECK(panel.width > 0);
                OA_CHECK(panel.y > editing.seat_bar.y + editing.seat_bar.height);
                OA_CHECK(panel.y + panel.height < editing.dock.y);
                if (beside)
                    OA_CHECK(panel.x + panel.width < editing.inspector.x);
                OA_CHECK(editing.editor_rows >= std::size_t{panels::least_editor_rows});
                OA_CHECK(editing.editor_file_rows == editing.editor_rows);
                OA_CHECK(
                    editing.editor_gutter.width == panels::editor_gutter_width &&
                    editing.editor_gutter.x < editing.editor_numbers.x &&
                    editing.editor_numbers.x < editing.editor_text.x
                );
                // The fold marks lie between the breakpoints and the numbers,
                // the scroll bar at the lines' right.
                OA_CHECK(
                    editing.editor_folds.x ==
                        editing.editor_gutter.x + editing.editor_gutter.width &&
                    editing.editor_folds.width == panels::editor_fold_width &&
                    editing.editor_numbers.x == editing.editor_folds.x + panels::editor_fold_width
                );
                OA_CHECK(
                    editing.editor_scroll.x == editing.editor_text.x + editing.editor_text.width &&
                    editing.editor_scroll.width == panels::editor_scroll_width &&
                    editing.editor_scroll.x + editing.editor_scroll.width <= panel.x + panel.width
                );
                OA_CHECK(
                    oa::ui::kit::hit(
                        editing.list, {editing.editor_folds.x + 2, editing.editor_folds.y + 2}
                    ) == panels::editor_folds
                );
                OA_CHECK(
                    oa::ui::kit::hit(
                        editing.list, {editing.editor_scroll.x + 2, editing.editor_scroll.y + 2}
                    ) == panels::editor_scroll
                );
                OA_CHECK(panels::covers(editing, {panel.x + 2, panel.y + 2}));
                OA_CHECK(
                    oa::ui::kit::hit(
                        editing.list, {editing.editor_save.x + 2, editing.editor_save.y + 2}
                    ) == panels::editor_save
                );
                OA_CHECK(
                    oa::ui::kit::hit(
                        editing.list, {editing.editor_text.x + 4, editing.editor_text.y + 4}
                    ) == panels::editor_text
                );
                OA_CHECK(
                    oa::ui::kit::hit(
                        editing.list, {editing.editor_files.x + 4, editing.editor_files.y + 4}
                    ) == panels::editor_files
                );
                OA_CHECK(editing.editor_choices.width == 0);
                // A suspended brain's choices lie in a band over the status
                // line, the lines above it keeping their least rows.
                const panels::Layout choosing =
                    panels::lay_out(size, seats, words, nullptr, beside, true, {}, true);
                controls_fit(choosing, name);
                const oa::ui::kit::Rect& band = choosing.editor_choices;
                OA_CHECK(band.width > 0);
                OA_CHECK(band.y + band.height <= choosing.editor_status.y);
                OA_CHECK(band.y >= choosing.editor_text.y + choosing.editor_text.height);
                OA_CHECK(choosing.editor_rows >= std::size_t{panels::least_editor_rows});
                OA_CHECK(choosing.editor_rows < editing.editor_rows);
                OA_CHECK(
                    choosing.editor_reload_continue.x + choosing.editor_reload_continue.width <
                        choosing.editor_continue.x &&
                    choosing.editor_continue.x + choosing.editor_continue.width <
                        choosing.editor_engine.x &&
                    choosing.editor_engine.x + choosing.editor_engine.width <= band.x + band.width
                );
                for (const auto& [rect, id] :
                     {std::pair{choosing.editor_reload_continue, panels::editor_reload_continue},
                      std::pair{choosing.editor_continue, panels::editor_continue},
                      std::pair{choosing.editor_engine, panels::editor_engine}})
                    OA_CHECK(oa::ui::kit::hit(choosing.list, {rect.x + 2, rect.y + 2}) == id);
            }
        }
    }

    // A point of the editor's lines is a line and a character, six points
    // a character with no fonts; a point of its list is a file.
    lab::BrainLabEditor editor;
    editor.files = {"brain.lua", "lua/raid.lua"};
    lab::BrainLabBuffer buffer;
    buffer.path = "brain.lua";
    buffer.area = oa::ui::kit::text_area("first\n\tsecond\nthird");
    editor.buffers.push_back(buffer);
    const panels::Layout editing = panels::lay_out({1152, 656}, 2, words, nullptr, false, true);
    const int32_t text_x = editing.editor_text.x + 2;
    const int32_t second_y = editing.editor_text.y + panels::row_height + 2;
    std::optional<oa::ui::kit::AreaPlace> place = panels::editor_place(
        editing, editor, {text_x + 2 * 6 + 1, editing.editor_text.y + 2}, nullptr
    );
    OA_CHECK(place && place->line == 0 && place->column == 2);
    // The tab shows as four characters: the fifth is the 'e' of second.
    place = panels::editor_place(editing, editor, {text_x + 5 * 6 + 1, second_y}, nullptr);
    OA_CHECK(place && place->line == 1 && place->column == 2);
    place = panels::editor_place(
        editing, editor, {text_x + 900, second_y + panels::row_height * 9}, nullptr
    );
    OA_CHECK(place && place->line == 2 && place->column == 5);
    OA_CHECK(
        !panels::editor_place(editing, editor, {editing.editor_files.x + 2, second_y}, nullptr)
    );
    OA_CHECK(
        panels::editor_file_at(
            editing,
            editor,
            {editing.editor_files.x + 2, editing.editor_files.y + panels::row_height + 2}
        ) == std::optional<std::size_t>{1}
    );
    OA_CHECK(!panels::editor_file_at(
        editing,
        editor,
        {editing.editor_files.x + 2, editing.editor_files.y + panels::row_height * 2 + 2}
    ));

    // With a block folded, a row is the shown line; a fold mark's row names
    // the block's first line.
    lab::BrainLabEditor folding = folding_editor();
    folding.rows = editing.editor_rows;
    lab::BrainLabBuffer& folded = folding.buffers[0];
    OA_CHECK(lab::brain_lab_fold(folded, 7));
    const auto row_y = [&](std::size_t row) {
        return editing.editor_text.y + static_cast<int32_t>(row) * panels::row_height + 2;
    };
    place = panels::editor_place(editing, folding, {text_x + 1, row_y(7)}, nullptr);
    OA_CHECK(place && place->line == 19);
    OA_CHECK(
        panels::editor_fold_at(editing, folding, {editing.editor_folds.x + 2, row_y(6)}) ==
        std::optional<std::size_t>{6}
    );
    OA_CHECK(
        panels::editor_fold_at(editing, folding, {editing.editor_folds.x + 2, row_y(5)}) ==
        std::optional<std::size_t>{5}
    );
    OA_CHECK(!panels::editor_fold_at(editing, folding, {editing.editor_folds.x + 2, row_y(0)}));
    OA_CHECK(!panels::editor_fold_at(editing, folding, {text_x + 1, row_y(6)}));
    // The pauses take the first rows: a row is a pause, the lines start below.
    folding.pauses.resize(2);
    folding.pauses[1].path = "brain.lua";
    folding.pauses[1].line = 3;
    OA_CHECK(
        panels::editor_listed_at(editing, folding, {text_x + 1, row_y(1)}) ==
        std::optional<std::size_t>{1}
    );
    OA_CHECK(!panels::editor_listed_at(editing, folding, {text_x + 1, row_y(2)}));
    place = panels::editor_place(editing, folding, {text_x + 1, row_y(2)}, nullptr);
    OA_CHECK(place && place->line == 0);
    OA_CHECK(
        panels::editor_lines(editing, folding).y == editing.editor_text.y + 2 * panels::row_height
    );
    // An error takes the first row and its traceback's place the next; a
    // press on either is a listed row, and a tip there, or on the error's
    // line, gives its whole words.
    lab::BrainLabEditor erring = folding_editor();
    erring.rows = editing.editor_rows;
    lab::BrainLabSuspend error;
    error.tick = 40;
    error.path = "brain.lua";
    error.line = 1;
    error.message = "attempt to index a nil value";
    error.traceback = "stack traceback:\n\tbrain.lua:1: in main chunk\n";
    erring.errors.push_back(error);
    OA_CHECK(
        panels::editor_listed_at(editing, erring, {text_x + 1, row_y(0)}) ==
            std::optional<std::size_t>{0} &&
        panels::editor_listed_at(editing, erring, {text_x + 1, row_y(1)}) ==
            std::optional<std::size_t>{1} &&
        !panels::editor_listed_at(editing, erring, {text_x + 1, row_y(2)})
    );
    panels::View tipped;
    tipped.editor = &erring;
    tipped.editor_seats = 0b1;
    OA_CHECK(
        panels::tip_text(editing, tipped, words, nullptr, {text_x + 1, row_y(0)}) ==
        "attempt to index a nil value"
    );
    OA_CHECK(
        panels::tip_text(editing, tipped, words, nullptr, {text_x + 1, row_y(1)}) ==
        "brain.lua:1: in main chunk"
    );
    OA_CHECK(
        panels::tip_text(editing, tipped, words, nullptr, {text_x + 1, row_y(2)}) ==
        "attempt to index a nil value"
    );
    OA_CHECK(panels::tip_text(editing, tipped, words, nullptr, {text_x + 1, row_y(3)}).empty());
    // With every line shown nothing scrolls; with more lines than rows, the
    // bar's bottom puts the last lines in view.
    OA_CHECK(!panels::editor_scroll_at(
        editing, folding, {editing.editor_scroll.x + 2, editing.editor_scroll.y + 2}
    ));
    lab::BrainLabEditor tall;
    tall.rows = editing.editor_rows;
    lab::BrainLabBuffer lines;
    lines.path = "notes.txt";
    std::string text;
    for (int index = 0; index < 200; ++index)
        text += "line\n";
    lines.area = oa::ui::kit::text_area(text);
    tall.buffers.push_back(lines);
    const std::optional<std::size_t> bottom = panels::editor_scroll_at(
        editing,
        tall,
        {editing.editor_scroll.x + 2, editing.editor_scroll.y + editing.editor_scroll.height - 1}
    );
    OA_CHECK(
        bottom && *bottom + editing.editor_rows >= 200 && *bottom + editing.editor_rows <= 201
    );
    OA_CHECK(
        panels::editor_scroll_at(
            editing, tall, {editing.editor_scroll.x + 2, editing.editor_scroll.y}
        ) == std::optional<std::size_t>{0}
    );
    // Nothing is inspected, so there are no rows.
    OA_CHECK(panels::inspector_rows(panels::View{}, words).empty());

    // A press on the timeline names a tick: a mark's within three points
    // of it along the marks' strip, and the column's elsewhere. A press on
    // the console names the line drawn there.
    lab::BrainLabStreams streams;
    streams.reset(2);
    for (uint32_t tick = 1; tick <= 101; ++tick) {
        lab::BrainLabSample sample;
        sample.tick = tick;
        streams.take_sample(0, sample);
        streams.take_sample(1, sample);
    }
    streams.take_stop(0, 41, "steady: onTick: brain.lua:3: boom", "");
    streams.take_print(1, 50, "a print");
    const panels::Layout laid = panels::lay_out({1152, 656}, 2, words, nullptr);
    panels::View view;
    view.streams = &streams;
    const auto column_of = [&](uint32_t tick) {
        return laid.marks.x +
               static_cast<int32_t>(static_cast<int64_t>(tick - 1) * (laid.marks.width - 1) / 100);
    };
    OA_CHECK(
        panels::timeline_tick_at(laid, view, {column_of(41) + 2, laid.marks.y + 2}) ==
        std::optional<uint32_t>{41}
    );
    OA_CHECK(
        panels::timeline_tick_at(laid, view, {column_of(70), laid.graphs[1].y + 3}) ==
        std::optional<uint32_t>{70}
    );
    OA_CHECK(
        panels::timeline_tick_at(
            laid, view, {laid.marks.x + laid.marks.width - 1, laid.marks.y + 2}
        ) == std::optional<uint32_t>{101}
    );
    OA_CHECK(!panels::timeline_tick_at(laid, view, {laid.lines.x + 2, laid.lines.y + 2}));
    OA_CHECK(
        !panels::timeline_tick_at(laid, panels::View{}, {column_of(70), laid.graphs[1].y + 3})
    );
    const lab::BrainLabLine* pressed =
        panels::console_line_at(laid, view, {laid.lines.x + 20, laid.lines.y + 2});
    OA_CHECK(pressed != nullptr && pressed->text == "steady: onTick: brain.lua:3: boom");
    pressed = panels::console_line_at(
        laid, view, {laid.lines.x + 20, laid.lines.y + panels::row_height + 2}
    );
    OA_CHECK(pressed != nullptr && pressed->text == "a print");
    OA_CHECK(!panels::console_line_at(
        laid, view, {laid.lines.x + 20, laid.lines.y + panels::row_height * 2 + 2}
    ));
    OA_CHECK(!panels::console_line_at(laid, view, {laid.timeline.x + 2, laid.timeline.y + 2}));
}

/// A font whose every byte is a block 2 to 5 points wide and 8 high, for
/// both roles, so a layout measures without the game's fonts.
///
/// @return the fonts
oa::ui::kit::Fonts block_fonts() {
    oa::ui::frontend_renderer::TextFont font;
    font.font.nominal_height = 8;
    constexpr uint8_t ink_index = 1;
    for (int byte = 0; byte < 256; ++byte) {
        const auto width = static_cast<uint16_t>(2 + byte % 4);
        constexpr uint16_t height = 8;
        const auto count = static_cast<std::size_t>(width) * height;
        std::vector<uint8_t> pixels(count, ink_index);
        std::vector<uint8_t> coverage(count, 1);
        font.font.glyphs[static_cast<std::size_t>(byte)] =
            oa::formats::fnt::Glyph{width, height, 0, 0, std::move(pixels), std::move(coverage)};
    }
    font.ink[ink_index] = static_cast<uint16_t>(oa::ui::frontend_renderer::blend_opaque);
    return {font, font, {}, {}};
}

/// The colour of a seat in the setup's tests: a different red for each.
///
/// @param seat the seat, from 0
/// @return its colour
oa::ui::kit::Colour test_seat_colour(std::size_t seat) {
    return {static_cast<uint8_t>(40 + seat * 20), 10, 200};
}

/// A setup's view: a 16 by 16 map with four start positions, StartPos1,
/// 2, 3 and 5 (no StartPos4), and seats that read where they start.
///
/// @param seats the seats
/// @return the view
oa::app::brain_lab_setup::View setup_view(std::size_t seats) {
    namespace setup = oa::app::brain_lab_setup;
    setup::View view;
    view.map.title = "Ashap Plateau";
    view.map.facts = "4 players · 16 x 16";
    view.map.start_line = "4 start positions. Point at a seat to see where it starts.";
    view.map.placeholder = "No preview";
    view.map.squares_wide = 16;
    view.map.squares_high = 16;
    view.map.starts = {{0, 16, 16}, {1, 200, 16}, {2, 16, 120}, {4, 200, 120}};
    for (std::size_t seat = 0; seat < seats; ++seat) {
        setup::SeatView& row = view.seats.emplace_back();
        row.label = "Seat " + std::to_string(seat + 1);
        row.player = "Built-in · Hard";
        row.side = seat % 2 == 0 ? "ARM" : "CORE";
        row.team = "No team";
        row.colour = test_seat_colour(seat);
        const std::optional<std::size_t> own = setup::seat_start(view.map.starts, seat);
        row.placed = own.has_value();
        row.start_line =
            own ? "Seat " + std::to_string(seat + 1) + " starts at position " +
                      std::to_string(view.map.starts[*own].index + 1) + "."
                : "Seat " + std::to_string(seat + 1) + " has no start position on this map.";
    }
    view.seat_count = std::to_string(seats);
    view.fewer = seats > 2;
    view.more = seats < 10;
    if (seats > 4)
        view.problem = "This map has start positions for 4 players.";
    return view;
}

/// The setup's words in English.
///
/// @return the words
oa::app::brain_lab_setup::Words setup_words() {
    oa::app::brain_lab_setup::Words words;
    words.title = "Brain Lab";
    words.context = "Every seat is a computer player";
    words.seats = "Seats";
    words.fewer = "Fewer seats";
    words.more = "More seats";
    words.choose_map = "Choose map…";
    words.cancel = "Cancel";
    words.start = "Start";
    words.close = "Close";
    words.view_keys = "In the match, Tab and Shift+Tab show each seat's view, and Q the whole map.";
    words.least_team = "No team";
    return words;
}

void a_seat_is_pointed_at_by_its_controls() {
    namespace setup = oa::app::brain_lab_setup;
    namespace kit = oa::ui::kit;
    for (std::size_t seat = 0; seat < 10; ++seat)
        for (const setup::SeatPart part :
             {setup::SeatPart::label,
              setup::SeatPart::player,
              setup::SeatPart::side,
              setup::SeatPart::team}) {
            const std::optional<setup::SeatControl> found =
                setup::seat_of(setup::seat_control(seat, part));
            OA_CHECK(found && found->seat == seat && found->part == part);
        }
    OA_CHECK(!setup::seat_of(setup::choose_map));
    OA_CHECK(!setup::seat_of(setup::start_button));
    kit::Interaction interaction;
    OA_CHECK(!setup::pointed_seat(interaction, 3));
    interaction.hovered = setup::seat_control(1, setup::SeatPart::player);
    OA_CHECK(setup::pointed_seat(interaction, 3) == std::optional<std::size_t>{1});
    interaction.hovered = setup::seat_control(2, setup::SeatPart::label);
    OA_CHECK(setup::pointed_seat(interaction, 3) == std::optional<std::size_t>{2});
    // A seat the setup no longer has is pointed at by nothing.
    OA_CHECK(!setup::pointed_seat(interaction, 2));
    // The focus points at a seat only while its ring shows: keys and a pad.
    interaction.hovered = kit::no_control;
    interaction.focused = setup::seat_control(0, setup::SeatPart::team);
    OA_CHECK(!setup::pointed_seat(interaction, 3));
    interaction.focus_shown = true;
    OA_CHECK(setup::pointed_seat(interaction, 3) == std::optional<std::size_t>{0});
    interaction.pointer_hid_ring = true;
    OA_CHECK(!setup::pointed_seat(interaction, 3));
    // The pointer wins over the focus.
    interaction.pointer_hid_ring = false;
    interaction.hovered = setup::seat_control(2, setup::SeatPart::side);
    OA_CHECK(setup::pointed_seat(interaction, 3) == std::optional<std::size_t>{2});
}

void a_fixed_seat_starts_at_its_own_position() {
    namespace setup = oa::app::brain_lab_setup;
    const std::vector<setup::Start> starts{{0, 16, 16}, {1, 200, 16}, {2, 16, 120}, {4, 200, 120}};
    OA_CHECK(setup::seat_start(starts, 0) == std::optional<std::size_t>{0});
    OA_CHECK(setup::seat_start(starts, 2) == std::optional<std::size_t>{2});
    // StartPos5 is the fourth listed; the map has no StartPos4.
    OA_CHECK(setup::seat_start(starts, 4) == std::optional<std::size_t>{3});
    OA_CHECK(!setup::seat_start(starts, 3));
    OA_CHECK(!setup::seat_start(starts, 9));
    OA_CHECK(!setup::seat_start({}, 0));
}

void the_preview_places_start_positions() {
    namespace setup = oa::app::brain_lab_setup;
    namespace kit = oa::ui::kit;
    const kit::Rect square{10, 20, 144, 144};
    // A square map fills the square; a wide one is centred down it and a
    // tall one across it, at its shape in squares.
    const kit::Rect whole = setup::map_area(square, 16, 16);
    OA_CHECK(whole.x == 10 && whole.y == 20 && whole.width == 144 && whole.height == 144);
    const kit::Rect wide = setup::map_area(square, 32, 16);
    OA_CHECK(wide.x == 10 && wide.width == 144 && wide.height == 72 && wide.y == 20 + 36);
    const kit::Rect tall = setup::map_area(square, 8, 16);
    OA_CHECK(tall.y == 20 && tall.height == 144 && tall.width == 72 && tall.x == 10 + 36);
    const kit::Rect sizeless = setup::map_area(square, 0, 16);
    OA_CHECK(sizeless.x == square.x && sizeless.width == square.width);
    // A 16 by 16 map's minimap shows 224 by 128 world pixels.
    const kit::Point corner = setup::start_point(whole, 16, 16, 0, 0);
    OA_CHECK(corner.x == 10 && corner.y == 20);
    const kit::Point middle = setup::start_point(whole, 16, 16, 112, 64);
    OA_CHECK(middle.x == 10 + 72 && middle.y == 20 + 72);
    const kit::Point quarter = setup::start_point(wide, 32, 16, 120, 32);
    // 32 squares wide show 480 world pixels: 120 is a quarter of 144.
    OA_CHECK(quarter.x == 10 + 36 && quarter.y == wide.y + 18);
    // A place off the shown part is held to its edge.
    const kit::Point past = setup::start_point(whole, 16, 16, 4000, -40);
    OA_CHECK(past.x == 10 + 223 * 144 / 224 && past.y == 20);
    OA_CHECK(past.x < whole.x + whole.width);
    // A map too small for the minimap's margins shows all of itself.
    const kit::Point small = setup::start_point(whole, 2, 2, 16, 16);
    OA_CHECK(small.x == 10 + 72 && small.y == 20 + 72);
}

void the_preview_marks_every_start_and_the_pointed_seat() {
    namespace setup = oa::app::brain_lab_setup;
    namespace kit = oa::ui::kit;
    const kit::Rect square{100, 40, 144, 144};
    const setup::View view = setup_view(5);
    const auto inside = [&](const kit::Rect& rect) {
        return rect.x >= square.x && rect.y >= square.y &&
               rect.x + rect.width <= square.x + square.width &&
               rect.y + rect.height <= square.y + square.height;
    };
    // Fixed starts: every position is marked faintly, those a seat plays in
    // its colour; StartPos5 is seat 5's.
    const std::vector<setup::StartMark> quiet =
        setup::start_marks(view.map, view.seats, {}, square);
    OA_CHECK(quiet.size() == 4);
    for (std::size_t place = 0; place < quiet.size(); ++place) {
        OA_CHECK(quiet[place].kind == setup::MarkKind::faint && quiet[place].start == place);
        OA_CHECK(quiet[place].seat_colour);
        OA_CHECK(inside(quiet[place].rect));
    }
    OA_CHECK(quiet[3].colour == test_seat_colour(4));
    // Seat 2 pointed at: its own position, larger, in its colour, over StartPos2.
    const std::vector<setup::StartMark> second =
        setup::start_marks(view.map, view.seats, std::size_t{1}, square);
    OA_CHECK(second.size() == 5);
    const setup::StartMark& own = second.back();
    OA_CHECK(own.kind == setup::MarkKind::seat && own.start == 1);
    OA_CHECK(own.colour == test_seat_colour(1));
    OA_CHECK(own.rect.width > quiet[1].rect.width && inside(own.rect));
    const kit::Point centre = setup::start_point(square, 16, 16, 200, 16);
    OA_CHECK(
        own.rect.x <= centre.x && centre.x < own.rect.x + own.rect.width &&
        own.rect.y <= centre.y && centre.y < own.rect.y + own.rect.height
    );
    // Seat 4 has no position on this map: no mark of its own.
    OA_CHECK(setup::start_marks(view.map, view.seats, std::size_t{3}, square).size() == 4);
    // A seat with no start position is told apart.
    OA_CHECK(!view.seats[3].placed && view.seats[4].placed);
    // Random starts: every faint mark is plain, and the pointed seat rings
    // every position.
    setup::View random = view;
    random.map.random = true;
    const std::vector<setup::StartMark> rings =
        setup::start_marks(random.map, random.seats, std::size_t{0}, square);
    OA_CHECK(rings.size() == 8);
    for (std::size_t place = 0; place < 4; ++place) {
        OA_CHECK(!rings[place].seat_colour && rings[place].colour == kit::colour::text);
        OA_CHECK(rings[4 + place].kind == setup::MarkKind::ring);
        OA_CHECK(rings[4 + place].colour == test_seat_colour(0) && inside(rings[4 + place].rect));
    }
    // A seat past the players the map takes colours no position and has no
    // mark of its own, though the map has a position for it.
    setup::View crowded = view;
    crowded.seats[4].placed = false;
    const std::vector<setup::StartMark> past =
        setup::start_marks(crowded.map, crowded.seats, std::size_t{4}, square);
    OA_CHECK(past.size() == 4 && !past[3].seat_colour && past[3].colour == kit::colour::text);
    // A map whose size is not known places none.
    setup::View sizeless = view;
    sizeless.map.squares_wide = 0;
    OA_CHECK(setup::start_marks(sizeless.map, sizeless.seats, std::size_t{0}, square).empty());
    // A position in a corner keeps its mark inside the square.
    setup::View cornered = view;
    cornered.map.starts = {{0, 0, 0}, {1, 100000, 100000}};
    for (const setup::StartMark& mark :
         setup::start_marks(cornered.map, cornered.seats, std::size_t{1}, square))
        OA_CHECK(inside(mark.rect));
}

void the_setup_fits_three_windows() {
    namespace setup = oa::app::brain_lab_setup;
    namespace kit = oa::ui::kit;
    const kit::Fonts fonts = block_fonts();
    const setup::Words words = setup_words();
    // The frames the OA layer gives a 640x480, a 960x540 and a 1280x720 window.
    const std::array<std::pair<kit::Frame, std::string_view>, 3> frames{{
        {{{0, 0, 640, 480}, kit::SizeClass::compact, 100}, "compact"},
        {{{0, 0, 960, 540}, kit::SizeClass::regular, 200}, "regular"},
        {{{0, 0, 1280, 720}, kit::SizeClass::large, 200}, "large"},
    }};
    std::vector<uint8_t> pixels(std::size_t{256} * 256 * 4, 90);
    for (const auto& [frame, name] : frames) {
        for (const std::size_t seats : {std::size_t{2}, std::size_t{10}}) {
            setup::View view = setup_view(seats);
            view.map.picture = {256, 256, std::span<const uint8_t>(pixels)};
            const kit::Point size = setup::window_size(frame, seats);
            OA_CHECK(size.x <= frame.area.width && size.y <= frame.area.height);
            const kit::DisplayList list =
                setup::lay_out(view, words, kit::Interaction{}, frame, fonts);
            const std::string problem = kit::name_problem(list);
            OA_CHECK(problem.empty());
            if (!problem.empty())
                std::fprintf(stderr, "%s\n", problem.c_str());
            for (const kit::Control& control : list.controls) {
                const kit::Rect& rect = control.rect;
                const bool inside = rect.x >= 0 && rect.y >= 0 && rect.width > 0 &&
                                    rect.height > 0 && rect.x + rect.width <= size.x &&
                                    rect.y + rect.height <= size.y;
                OA_CHECK(inside);
                for (const kit::Control& other : list.controls) {
                    if (&other == &control)
                        continue;
                    const kit::Rect& with = other.rect;
                    const bool meet =
                        rect.x < with.x + with.width && with.x < rect.x + rect.width &&
                        rect.y < with.y + with.height && with.y < rect.y + rect.height;
                    OA_CHECK(!meet);
                    if (meet)
                        std::fprintf(
                            stderr,
                            "%s meets %s at %.*s\n",
                            control.name.c_str(),
                            other.name.c_str(),
                            int(name.size()),
                            name.data()
                        );
                }
            }
            // The map's column is at the right, the preview square at the top,
            // the seats at the left of it.
            const kit::Control* preview = kit::control_of(list, setup::map_preview);
            const kit::Control* choose = kit::control_of(list, setup::choose_map);
            const kit::Control* player =
                kit::control_of(list, setup::seat_control(seats - 1, setup::SeatPart::team));
            OA_CHECK(preview != nullptr && choose != nullptr && player != nullptr);
            OA_CHECK(preview->rect.width == setup::preview_side(size.x));
            OA_CHECK(preview->rect.width == preview->rect.height);
            OA_CHECK(player->rect.x + player->rect.width < preview->rect.x);
            OA_CHECK(choose->rect.y > preview->rect.y + preview->rect.height);
            OA_CHECK(preview->name == "brain-lab.map" && preview->text == "Ashap Plateau");
            OA_CHECK(choose->name == "brain-lab.map.choose" && choose->focusable);
            OA_CHECK(!preview->focusable && preview->enabled);
            // Choose map comes first in Tab's order, then the seat count.
            OA_CHECK(!list.tab_order.empty() && list.tab_order.front() == setup::choose_map);
            bool picture = false;
            for (const kit::Item& item : list.items)
                if (item.role == kit::Role::picture && item.rect.x == preview->rect.x &&
                    item.rect.width == preview->rect.width &&
                    std::holds_alternative<kit::PictureLook>(item.look))
                    picture = true;
            OA_CHECK(picture);
        }
    }
}

void the_setup_shows_the_pointed_seats_start() {
    namespace setup = oa::app::brain_lab_setup;
    namespace kit = oa::ui::kit;
    const kit::Fonts fonts = block_fonts();
    const kit::Frame frame{{0, 0, 640, 480}, kit::SizeClass::compact, 100};
    const setup::View view = setup_view(5);
    const auto starts_line = [&](const kit::DisplayList& list) {
        const kit::Control* line = kit::control_of(list, setup::start_text);
        return line != nullptr ? line->text : std::string();
    };
    const auto seat_dots = [&](const kit::DisplayList& list, kit::Colour colour, int32_t least) {
        const kit::Control* preview = kit::control_of(list, setup::map_preview);
        std::vector<kit::Rect> dots;
        for (const kit::Item& item : list.items)
            if (preview != nullptr && item.role == kit::Role::fill && item.colour == colour &&
                item.rect.width >= least && item.rect.x >= preview->rect.x &&
                item.rect.x + item.rect.width <= preview->rect.x + preview->rect.width)
                dots.push_back(item.rect);
        return dots;
    };
    // Nothing pointed at: the map's own line, every start faint.
    const kit::DisplayList idle = setup::lay_out(view, setup_words(), {}, frame, fonts);
    OA_CHECK(starts_line(idle) == view.map.start_line);
    OA_CHECK(seat_dots(idle, test_seat_colour(1), 1).empty());
    std::size_t faint = 0;
    for (const kit::Item& item : idle.items)
        if (item.role == kit::Role::blend && item.colour != kit::colour::edge_dark)
            ++faint;
    OA_CHECK(faint == view.map.starts.size());
    // The pointer on seat 2's player: its line and a dot in its colour at
    // StartPos2, in the preview's top right.
    kit::Interaction hover;
    hover.hovered = setup::seat_control(1, setup::SeatPart::player);
    const kit::DisplayList second = setup::lay_out(view, setup_words(), hover, frame, fonts);
    OA_CHECK(starts_line(second) == "Seat 2 starts at position 2.");
    const std::vector<kit::Rect> dots = seat_dots(second, test_seat_colour(1), 6);
    OA_CHECK(dots.size() == 1);
    const kit::Control* preview = kit::control_of(second, setup::map_preview);
    if (dots.size() == 1 && preview != nullptr) {
        OA_CHECK(dots[0].x > preview->rect.x + preview->rect.width / 2);
        OA_CHECK(dots[0].y < preview->rect.y + preview->rect.height / 2);
    }
    // The focus on seat 1's team, with its ring shown, points at seat 1.
    kit::Interaction keys;
    keys.focused = setup::seat_control(0, setup::SeatPart::team);
    keys.focus_shown = true;
    const kit::DisplayList first = setup::lay_out(view, setup_words(), keys, frame, fonts);
    OA_CHECK(starts_line(first) == "Seat 1 starts at position 1.");
    OA_CHECK(seat_dots(first, test_seat_colour(0), 6).size() == 1);
    // Seat 4 has no start position: its line says so, in the lock colour,
    // no dot shows, and its label is in the lock colour too.
    kit::Interaction unplaced;
    unplaced.hovered = setup::seat_control(3, setup::SeatPart::label);
    const kit::DisplayList fourth = setup::lay_out(view, setup_words(), unplaced, frame, fonts);
    OA_CHECK(starts_line(fourth) == "Seat 4 has no start position on this map.");
    OA_CHECK(seat_dots(fourth, test_seat_colour(3), 6).empty());
    bool locked_line = false;
    bool locked_label = false;
    for (const kit::Item& item : fourth.items) {
        if (item.role != kit::Role::text || item.colour != kit::colour::lock)
            continue;
        locked_line = locked_line || item.text.starts_with("Seat 4 has no");
        locked_label = locked_label || item.text == "Seat 4";
    }
    OA_CHECK(locked_line && locked_label);
    // START is off, and the line under the seats says why.
    const kit::Control* start = kit::control_of(fourth, setup::start_button);
    OA_CHECK(start != nullptr && !start->enabled);
    const kit::Control* problem = kit::control_of(fourth, setup::problem_text);
    OA_CHECK(problem != nullptr && problem->text == view.problem);
    // Random starts: the line is the seat's, and the seat rings each position.
    setup::View random = view;
    random.map.random = true;
    random.seats[1].start_line = "Seat 2 starts at one of these 4, at random.";
    const kit::DisplayList dealt = setup::lay_out(random, setup_words(), hover, frame, fonts);
    OA_CHECK(starts_line(dealt) == "Seat 2 starts at one of these 4, at random.");
    std::size_t rings = 0;
    for (const kit::Item& item : dealt.items)
        if (item.role == kit::Role::outline && item.colour == test_seat_colour(1))
            ++rings;
    OA_CHECK(rings == random.map.starts.size());
    // With no picture, the preview's place says so and the marks still show.
    setup::View bare = view;
    bare.map.picture = {};
    const kit::DisplayList placeholder = setup::lay_out(bare, setup_words(), hover, frame, fonts);
    bool said = false;
    for (const kit::Item& item : placeholder.items)
        said = said || (item.role == kit::Role::text && item.text == "No preview");
    OA_CHECK(said);
    OA_CHECK(seat_dots(placeholder, test_seat_colour(1), 6).size() == 1);
}

/// Returns the panels' words in English, as the fit check lays them out.
oa::app::brain_lab_panels::Words english_panel_words() {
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
    words.console = "Console";
    words.timeline = "Timeline";
    words.kinds = {
        "Prints", "Calls", "Orders", "Refused", "Sections", "Random draws", "Stops", "Debug"
    };
    words.all_seats = "All seats";
    words.pause = "Pause";
    words.resume = "Resume";
    words.step = "Step";
    words.run_to = "Run to tick";
    words.run = "Go";
    words.inspector = inspector_words();
    words.editor = "Editor";
    words.save = "Save";
    words.find = "Find";
    words.previous = "Previous";
    words.next = "Next";
    words.no_file = "No file is open.";
    words.reload = "Reload brain";
    words.seats = "Seats";
    words.collapse = "Collapse";
    words.expand = "Expand";
    words.move = "Drag to move";
    words.resize = "Drag to resize";
    words.instructions_tip = "The most in {ticks} ticks";
    return words;
}

void collapsed_and_moved_panels_lay_out() {
    namespace panels = oa::app::brain_lab_panels;
    namespace kit = oa::ui::kit;
    const panels::Words words = english_panel_words();
    for (const kit::Point size :
         {kit::Point{512, 416}, kit::Point{1152, 656}, kit::Point{896, 508}}) {
        const panels::Layout open = panels::lay_out(size, 3, words, nullptr, true, true);
        controls_fit(open, "open");
        // Each panel's collapse button lies on its title bar.
        OA_CHECK(
            kit::hit(
                open.list, {open.seat_window.collapse.x + 4, open.seat_window.collapse.y + 4}
            ) == panels::seats_collapse
        );
        OA_CHECK(
            kit::hit(
                open.list, {open.clock_window.collapse.x + 4, open.clock_window.collapse.y + 4}
            ) == panels::dock_collapse
        );
        OA_CHECK(
            kit::hit(open.list, {open.clock_window.grip.x + 2, open.clock_window.grip.y + 4}) ==
            panels::dock_grip
        );
        OA_CHECK(
            kit::hit(open.list, {open.dock_split.x + 1, open.dock_split.y + 20}) ==
            panels::dock_split
        );
        OA_CHECK(
            kit::hit(
                open.list, {open.inspector_window.resize.x + 3, open.inspector_window.resize.y + 3}
            ) == panels::inspector_resize
        );

        // Collapsed, the seat bar is its heading row (a title band), the dock
        // its clock strip, the inspector and the editor their title bands,
        // and the battlefield shows between.
        panels::Memory memory;
        for (bool& collapsed : memory.collapsed)
            collapsed = true;
        const panels::Layout shut = panels::lay_out(size, 3, words, nullptr, true, true, memory);
        controls_fit(shut, "collapsed");
        OA_CHECK(shut.seat_bar.height == kit::mini_title_height && shut.rows.empty());
        OA_CHECK(shut.dock.height == shut.clock.height && shut.line_rows == 0);
        OA_CHECK(shut.clock.height % panels::clock_height == 0);
        OA_CHECK(shut.inspector.height == kit::mini_title_height && shut.inspector_row_count == 0);
        OA_CHECK(shut.editor.height == kit::mini_title_height && shut.editor_rows == 0);
        OA_CHECK(!panels::covers(shut, {size.x / 3, size.y / 2}));
        OA_CHECK(panels::covers(shut, {shut.clock.x + 2, shut.clock.y + 2}));
        OA_CHECK(
            kit::hit(
                shut.list, {shut.seat_window.collapse.x + 4, shut.seat_window.collapse.y + 4}
            ) == panels::seats_collapse
        );

        // The console collapsed: a strip at the dock's top; the timeline takes the width.
        panels::Memory console_shut;
        console_shut.collapsed[static_cast<std::size_t>(panels::LabPanel::console)] = true;
        const panels::Layout wide =
            panels::lay_out(size, 3, words, nullptr, false, false, console_shut);
        controls_fit(wide, "console collapsed");
        OA_CHECK(wide.console.height == kit::mini_title_height && wide.line_rows == 0);
        OA_CHECK(wide.timeline.width > open.timeline.width && wide.graphs[3].height > 0);
        OA_CHECK(wide.dock.height == panels::lay_out(size, 3, words, nullptr).dock.height);

        // A dragged dock and split; a floating inspector leaves the dock whole.
        panels::Memory moved;
        moved.dock_height = 200;
        moved.console_share = 40;
        moved.inspector_place = panels::Place{{false, 40}, {false, 60}};
        moved.inspector_size = {200, 150};
        const panels::Layout dragged = panels::lay_out(size, 3, words, nullptr, true, false, moved);
        const int32_t left_over =
            size.y - (dragged.seat_bar.y + dragged.seat_bar.height) - 2 * panels::margin;
        OA_CHECK(
            dragged.dock.height ==
            std::min(
                std::clamp(
                    200,
                    panels::least_dock,
                    std::max(left_over * panels::most_dock_share / 100, panels::least_dock)
                ),
                left_over
            )
        );
        OA_CHECK(dragged.console.width == (dragged.dock.width - panels::margin) * 40 / 100);
        OA_CHECK(
            dragged.inspector_floats && dragged.inspector.x == 40 && dragged.inspector.y == 60 &&
            dragged.inspector.width == 200 && dragged.inspector.height == 150
        );
        OA_CHECK(dragged.dock.width == size.x - 2 * panels::margin);
        OA_CHECK(
            dragged.inspector_row_count ==
            static_cast<std::size_t>(
                (150 - kit::mini_title_height - kit::mini_foot_height - 1) / panels::row_height
            )
        );
        OA_CHECK(panels::docked_inspector(dragged).width > 0);
    }
}

void the_console_wraps_and_the_inspector_collapses_its_parts() {
    namespace panels = oa::app::brain_lab_panels;
    namespace kit = oa::ui::kit;
    const panels::Words words = english_panel_words();
    // A dock dragged tall at 640x480, so the console has rows for a long stop.
    panels::Memory dragged;
    dragged.dock_height = 280;
    const panels::Layout laid =
        panels::lay_out({512, 416}, 2, words, nullptr, true, false, dragged);
    lab::BrainLabStreams streams;
    streams.reset(2);
    streams.take_print(0, 1, "short");
    std::string message =
        "steady-commander: tick: brain.lua:254: attempt to concatenate a nil value";
    for (int more = 0; more < 2; ++more)
        message += " (field 'squad' of local 'plan' in the onTick hook)";
    streams.take_stop(0, 2, message, "stack traceback:\n\tbrain.lua:254: in field 'think'\n");
    panels::View view;
    view.streams = &streams;
    const std::vector<panels::ConsoleRow> rows = panels::console_rows(laid, view, nullptr);
    // The stop wraps over several rows, none wider than the lines; every word shows.
    OA_CHECK(rows.size() >= 5);
    std::string joined;
    std::size_t stop_rows = 0;
    for (const panels::ConsoleRow& row : rows) {
        OA_CHECK(static_cast<int32_t>(row.text.size()) * 6 <= laid.lines.width - 57);
        if (row.line->kind == lab::BrainLabLineKind::stop && !row.line->traceback) {
            joined += (joined.empty() ? "" : " ") + row.text;
            ++stop_rows;
        }
    }
    OA_CHECK(stop_rows >= 2 && joined == message);
    OA_CHECK(rows.front().first && rows.front().text == "short");
    // A press on a stop's second row names the stop.
    std::size_t second = 0;
    for (std::size_t index = 0; index < rows.size(); ++index)
        if (rows[index].line->kind == lab::BrainLabLineKind::stop && !rows[index].first) {
            second = index;
            break;
        }
    const lab::BrainLabLine* pressed = panels::console_line_at(
        laid,
        view,
        {laid.lines.x + 80, laid.lines.y + static_cast<int32_t>(second) * panels::row_height + 2}
    );
    OA_CHECK(pressed != nullptr && pressed->text == message);

    // The inspector lists each part's rows under a header that collapses them.
    lab::BrainLabUnit unit;
    unit.id = 7;
    unit.type = "ARMPW";
    unit.name = "Peewee";
    unit.scripted = true;
    unit.pieces = {{"torso", {}, {}, false}, {"head", {}, {}, false}};
    view.unit = &unit;
    std::vector<lab::BrainLabRow> lines = panels::inspector_lines(view, words);
    const auto pieces = std::find_if(lines.begin(), lines.end(), [](const lab::BrainLabRow& row) {
        return row.tone == lab::BrainLabRowTone::heading &&
               row.section == lab::BrainLabSection::pieces;
    });
    OA_CHECK(pieces != lines.end() && pieces->count == "2");
    OA_CHECK(lines.back().label == "head" && lines.back().section == lab::BrainLabSection::pieces);
    const std::size_t all = lines.size();
    view.collapsed_sections = lab::brain_lab_section_bit(lab::BrainLabSection::pieces);
    lines = panels::inspector_lines(view, words);
    OA_CHECK(lines.size() == all - 2 && lines.back().tone == lab::BrainLabRowTone::heading);
    // Its headers are controls, expanded while their rows show.
    const panels::Layout tall = panels::lay_out({1152, 656}, 2, words, nullptr, true);
    const std::vector<kit::Control> headers = panels::section_controls(tall, view, words);
    bool found = false;
    for (const kit::Control& header : headers)
        if (header.name == "brain-lab-panels.inspector.section.pieces") {
            found = true;
            OA_CHECK(!header.expanded && header.id == panels::section_header + 7);
            OA_CHECK(
                panels::inspector_line_at(
                    tall, view, words, {header.rect.x + 2, header.rect.y + 2}
                ) == std::optional<std::size_t>{lines.size() - 1}
            );
        }
    OA_CHECK(found);
    // A row too long for its room shows whole in the tip.
    unit.pieces = {
        {"a_piece_whose_name_is_far_too_long_to_fit_its_column_of_the_rows", {}, {}, false}
    };
    view.collapsed_sections = 0;
    lines = panels::inspector_lines(view, words);
    const std::size_t last = lines.size() - 1;
    const int32_t last_y =
        tall.inspector_rows.y + static_cast<int32_t>(last) * panels::row_height + 2;
    OA_CHECK(last < tall.inspector_row_count);
    const std::string tip =
        panels::tip_text(tall, view, words, nullptr, {tall.inspector_rows.x + 20, last_y});
    OA_CHECK(tip.find("a_piece_whose_name_is_far_too_long") == 0);
    // A handle's tip says what it does.
    OA_CHECK(
        panels::tip_text(
            laid, view, words, nullptr, {laid.clock_window.grip.x + 2, laid.clock.y + 4}
        ) == "Drag to resize"
    );
}

} // namespace

void brain_record_result_lines_are_checked();

int main() {
    try {
        brain_record_result_lines_are_checked();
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
        debug_lines_are_shapes();
        each_brain_turn_draws_anew();
        samples_count_orders_and_fold_the_timeline();
        order_lines_name_their_unit();
        order_lines_read_as_words();
        a_hook_called_each_tick_folds_into_one_line();
        the_instructions_read_a_window_and_leave_the_opening_out();
        the_panels_layout_is_remembered();
        each_unit_keeps_its_orders();
        the_inspector_words_numbers_and_orders();
        the_inspector_lists_a_unit();
        lua_lines_take_their_colours();
        a_brain_folder_lists_its_files();
        a_file_is_saved_and_its_syntax_checked();
        a_traceback_names_its_source();
        an_installed_brain_is_copied_to_the_workbench();
        a_stale_classic_workbench_copy_is_the_shipped_package();
        the_editor_opens_finds_and_reads_changes();
        lua_blocks_fold();
        folded_blocks_show_as_one_line();
        folds_follow_their_lines();
        the_editor_takes_keys_only_while_it_has_them();
        the_caret_steps_over_folds_and_edits_open_them();
        find_scrolls_to_and_marks_what_it_finds();
        pause_lines_are_read();
        suspends_are_listed_and_marked();
        the_panels_fit_three_battlefields();
        a_seat_is_pointed_at_by_its_controls();
        a_fixed_seat_starts_at_its_own_position();
        the_preview_places_start_positions();
        the_preview_marks_every_start_and_the_pointed_seat();
        the_setup_fits_three_windows();
        the_setup_shows_the_pointed_seats_start();
        collapsed_and_moved_panels_lay_out();
        the_console_wraps_and_the_inspector_collapses_its_parts();
    } catch (const std::exception& failure) {
        std::fprintf(stderr, "app-brain-lab: %s\n", failure.what());
        return 1;
    }
    return oa::test::check_exit_status();
}
