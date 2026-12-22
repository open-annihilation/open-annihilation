// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Four players settle one battle room over loopback. Each room runs on a
// thread of its own and binds an address of its own in 127.0.0.0/8, which
// only Linux routes without configuration.

#include "loopback_address.hpp"
#include "lan.hpp"

#include "oa/kingdoms/netgame/launch.hpp"
#include "oa/kingdoms/session/recording.hpp"
#include "oa/kingdoms/session/recording/game_file.hpp"
#include "oa/kingdoms/ui/screens_skirmish/seating.hpp"
#include "oa/test/check.hpp"
#include "oa/test/scratch_directory.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <mutex>
#include <regex>
#include <set>
#include <sstream>
#include <string>
#include <thread>
#include <utility>
#include <vector>
#if defined(__linux__)
#include <unistd.h>
#endif

namespace {
using oa::kingdoms::app::LanRoom;
using oa::kingdoms::app::LanStage;

/// A player's name leaves room for the mark that tells another Open
/// Annihilation machine in the session's 16-byte short name: twelve
/// characters are taken and thirteen refused.
void names_fit_the_short_name() {
    std::ostringstream log;
    LanRoom room(true, log);
    OA_CHECK(!room.name("Thirteen-char", ""));
    OA_CHECK(room.name("Twelve-chars", "Quartet"));
}

/// The line about the recording is shown once, and a room records only when asked.
void the_recording_line_is_told_once() {
    std::ostringstream log;
    LanRoom room(true, log);
    OA_CHECK(!room.listening());
    OA_CHECK(!room.open_recording("never.tkd", "", "").empty());
    room.listen();
    OA_CHECK(room.listening());
    OA_CHECK(room.take_recording_note().empty());
    room.note_recording("This game is being recorded as Sunday.");
    OA_CHECK(room.take_recording_note() == "This game is being recorded as Sunday.");
    OA_CHECK(room.take_recording_note().empty());
    // A file that cannot be written ends the recording, and nothing is kept for it.
    OA_CHECK(!room.open_recording(std::filesystem::temp_directory_path(), "", "").empty());
    OA_CHECK(!room.listening());
}

#if defined(__linux__)
constexpr std::size_t players = 4;
constexpr std::array<const char*, players> names{"Ada", "Bea", "Cy", "Di"};

/// What one room printed, and how far it got.
struct Machine {
    std::ostringstream log;
    std::string error;
    std::string address;
    /// Where the room's recording goes once every room has settled.
    std::filesystem::path recording;
    std::string recording_problem;
    uint32_t id{};
    std::atomic<bool> settled{};
    // Set once error holds the reason the room stopped.
    std::atomic<bool> failed{};
};

/// Records why a room stopped.
void stop_with(Machine& machine, std::string error) {
    machine.error = std::move(error);
    machine.failed = true;
}

/// The roster of the last room confirmation in a log, one line per seat,
/// without the seat numbers, which each machine counts from its own player.
std::vector<std::string> last_roster(const std::string& log) {
    const auto at = log.rfind("Kingdoms room ");
    if (at == std::string::npos)
        return {};
    std::vector<std::string> rows;
    const std::regex seat("^Kingdoms seat \\d+ (.*)$");
    std::istringstream lines(log.substr(at));
    std::string line;
    std::getline(lines, line);
    while (std::getline(lines, line)) {
        std::smatch found;
        if (!std::regex_match(line, found, seat))
            break;
        rows.push_back(found[1]);
    }
    std::ranges::sort(rows);
    return rows;
}

/// Polls one room until every room has settled with all four players.
void play(Machine& machine, std::size_t index, const std::string& host, std::atomic<bool>& stop) {
    const bool hosting = index == 0;
    LanRoom room(hosting, machine.log);
    if (!room.name(names[index], "Quartet") ||
        !room.addresses(machine.address, hosting ? "" : host)) {
        stop_with(machine, "could not set the names or addresses");
        return;
    }
    if (!hosting) {
        for (int attempt = 0; !room.selection(); ++attempt) {
            if (attempt == 100 || stop) {
                stop_with(machine, "the game was not listed");
                return;
            }
            if (auto error = room.search(); !error.empty()) {
                stop_with(machine, error);
                return;
            }
        }
    }
    room.listen();
    if (auto error = room.connect(); !error.empty()) {
        stop_with(machine, error);
        return;
    }
    bool toggled = false;
    while (!stop) {
        if (auto error = room.poll(true); !error.empty()) {
            // Once the check is over, the rooms close one by one and the
            // others see their players leave.
            if (stop)
                break;
            stop_with(machine, error);
            return;
        }
        if (!hosting && !toggled && room.stage() == LanStage::seated) {
            if (auto error = room.toggle_guest_ready(); !error.empty()) {
                stop_with(machine, error);
                return;
            }
            toggled = true;
        }
        machine.settled = room.stage() == LanStage::ready && room.game().player_count == players;
        if (machine.settled && machine.id == 0) {
            machine.id = room.game().players[0].directplay_id;
            machine.recording_problem = room.open_recording(machine.recording, "a-mod", "1.0");
        }
    }
}

/// The sealed datagrams of one kind in a recording, each with its sender, as hex digits.
std::multimap<uint32_t, std::string> recorded_datagrams(
    const std::filesystem::path& path, oa::kingdoms::session::recording::game_file::ChunkKind kind
) {
    namespace game_file = oa::kingdoms::session::recording::game_file;
    std::ifstream in(path, std::ios::binary);
    const std::vector<uint8_t> bytes(std::istreambuf_iterator<char>(in), {});
    game_file::Header header;
    std::size_t at = 0;
    OA_CHECK(game_file::take_header(bytes, header, at) == nullptr);
    std::multimap<uint32_t, std::string> found;
    game_file::Chunk chunk;
    while (game_file::next_chunk(bytes, at, chunk) == game_file::Next::chunk) {
        if (chunk.kind != kind)
            continue;
        OA_CHECK(chunk.payload.size() > 8);
        std::string digits;
        for (const uint8_t byte : chunk.payload.subspan(8)) {
            digits += "0123456789abcdef"[byte >> 4];
            digits += "0123456789abcdef"[byte & 15];
        }
        const auto* id = chunk.payload.data();
        found.emplace(
            id[0] | id[1] << 8 | id[2] << 16 | static_cast<uint32_t>(id[3]) << 24, digits
        );
    }
    return found;
}

/// Each room's recording holds every datagram the room put on the wire, as it
/// was sealed, and only datagrams that the other rooms recorded as sent.
void check_recordings(const std::array<Machine, players>& machines) {
    namespace recording = oa::kingdoms::session::recording;
    using recording::game_file::ChunkKind;
    std::multimap<uint32_t, std::string> all_sent;
    for (std::size_t i = 0; i < players; ++i) {
        const auto& machine = machines[i];
        OA_CHECK(machine.recording_problem.empty());
        const auto read = recording::read_file(machine.recording);
        OA_CHECK(read.acceptable());
        OA_CHECK(read.map == "abnar's terrace" && read.mod == "a-mod" && read.player == names[i]);
        std::multiset<std::string> named;
        for (std::size_t at = 0; at < players && at < read.named.size(); ++at)
            named.insert(read.named[at].name);
        OA_CHECK(named == std::multiset<std::string>(names.begin(), names.end()));
        std::multiset<std::string> logged;
        const std::regex wire("Kingdoms (?:sent|agreement) frame [0-9a-f]+ sealed ([0-9a-f]+)");
        const auto log = machine.log.str();
        for (std::sregex_iterator line(log.begin(), log.end(), wire), end; line != end; ++line)
            logged.insert((*line)[1]);
        std::multiset<std::string> sent;
        for (const auto& [from, sealed] : recorded_datagrams(machine.recording, ChunkKind::sent)) {
            OA_CHECK(from == machine.id);
            sent.insert(sealed);
            all_sent.emplace(from, sealed);
        }
        OA_CHECK(!sent.empty() && sent == logged);
    }
    for (const auto& machine : machines) {
        const auto received = recorded_datagrams(machine.recording, ChunkKind::received);
        OA_CHECK(!received.empty());
        for (const auto& [from, sealed] : received) {
            const auto [first, last] = all_sent.equal_range(from);
            OA_CHECK(from != machine.id);
            OA_CHECK(std::any_of(first, last, [&](const auto& each) {
                return each.second == sealed;
            }));
        }
    }
}

void four_players_settle_the_room() {
    const auto pid = static_cast<unsigned>(::getpid());
    std::array<Machine, players> machines{};
    const auto scratch = oa::test::make_scratch_directory("kingdoms-lan-room");
    for (std::size_t i = 0; i < players; ++i) {
        machines[i].recording = scratch / (std::string(names[i]) + ".tkd");
        machines[i].address = "127." + std::to_string(81 + i) + "." +
                              std::to_string((pid >> 8) & 255) + "." + std::to_string(pid & 255);
    }
    std::atomic<bool> stop{};
    std::vector<std::thread> threads;
    threads.emplace_back(play, std::ref(machines[0]), 0, machines[0].address, std::ref(stop));
    std::this_thread::sleep_for(std::chrono::seconds(1));
    for (std::size_t i = 1; i < players; ++i) {
        threads.emplace_back(play, std::ref(machines[i]), i, machines[0].address, std::ref(stop));
        std::this_thread::sleep_for(std::chrono::milliseconds(300));
    }
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(90);
    const auto all = [&] {
        return std::ranges::all_of(machines, [](const Machine& m) { return m.settled.load(); });
    };
    const auto broken = [&] {
        return std::ranges::any_of(machines, [](const Machine& m) { return m.failed.load(); });
    };
    while (!all() && std::chrono::steady_clock::now() < deadline) {
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
        if (broken())
            break;
    }
    // A last moment for every room to hear the final ready marks.
    std::this_thread::sleep_for(std::chrono::milliseconds(500));
    const bool settled = all();
    stop = true;
    for (auto& thread : threads)
        thread.join();
    std::vector<std::vector<std::string>> rosters;
    for (auto& machine : machines)
        rosters.push_back(last_roster(machine.log.str()));
    if (!settled || broken())
        for (std::size_t i = 0; i < players; ++i)
            std::fprintf(
                stderr,
                "%s %s: %s\n%s\n",
                names[i],
                machines[i].address.c_str(),
                machines[i].error.c_str(),
                machines[i].log.str().c_str()
            );
    OA_CHECK(settled);
    for (const auto& machine : machines) {
        OA_CHECK(machine.error.empty());
        OA_CHECK(
            machine.log.str().find("Kingdoms room abnar's terrace players 4\n") != std::string::npos
        );
    }
    // Every machine lists the same four players, each by the name it gave,
    // with four colours and four groups, the host marked and every guest ready.
    OA_CHECK(rosters[0].size() == players);
    std::set<std::string> colours;
    std::set<std::string> groups;
    int hosts = 0;
    const std::regex row("^(\\S+) id \\d+ host (\\d) colour (\\d+) group (\\d+) ready (\\d)$");
    for (const auto& line : rosters[0]) {
        std::smatch found;
        OA_CHECK(std::regex_match(line, found, row));
        if (found.empty())
            continue;
        OA_CHECK(std::ranges::find(names, found[1].str()) != names.end());
        hosts += found[2] == "1";
        OA_CHECK(found[2] == "1" || found[5] == "1");
        colours.insert(found[3]);
        groups.insert(found[4]);
    }
    OA_CHECK(hosts == 1);
    OA_CHECK(colours.size() == players);
    OA_CHECK(groups.size() == players);
    for (const auto& roster : rosters)
        OA_CHECK(roster == rosters[0]);
    if (settled)
        check_recordings(machines);
    std::filesystem::remove_all(scratch);
}

/// A battle launched from the War Room: the host's room names its game
/// with the launch's session and password, the guest's room finds it at
/// the launch's address, and both are taken to the start.
void launched_room_reaches_the_start() {
    // Addresses of this run's own, so copies of the test can run together.
    const auto address = oa::kingdoms::app::tests::loopback_address;
    const auto host_address = address(94);
    const auto guest_address = address(95);
    const auto refused_address = address(96);
    // The launch's rules, as the network game's live settings hold them.
    auto& live = *oa::kingdoms::netgame::launch::net_get_online_launch_block();
    live.from_service = 1;
    live.max_units = 250;
    live.tournament = 1;
    live.watching = 1;
    live.kingdom = 2;
    live.team = 5;
    std::ostringstream host_log;
    std::ostringstream guest_log;
    LanRoom host(true, host_log);
    LanRoom guest(false, guest_log);
    OA_CHECK(prepare_launched_room(
                 guest,
                 false,
                 "oa_joiner",
                 "0c0ffee0d15ea5e0",
                 "secret",
                 "",
                 guest_address,
                 host_address,
                 "",
                 {}
    )
                 .empty());
    // With no host yet, a player's search gives the frame back at once. A
    // search that waits takes longer than this for one frame alone.
    const auto asked = std::chrono::steady_clock::now();
    for (int frame = 0; frame < 5; ++frame)
        OA_CHECK(search_launched_room(guest, "secret", {}, false).empty());
    OA_CHECK(std::chrono::steady_clock::now() - asked < std::chrono::milliseconds(1400));
    OA_CHECK(guest.stage() == LanStage::idle);
    OA_CHECK(prepare_launched_room(
                 host, true, "oa_host", "0c0ffee0d15ea5e0", "secret", "", host_address, "", "", {}
    )
                 .empty());
    OA_CHECK(std::string(host.host_info().map_name) == "abnar's terrace");
    std::atomic<bool> hosted{false};
    std::thread pump([&] {
        while (!hosted && host.poll(true).empty())
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
    });
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(15);
    std::string guest_error;
    while (guest_error.empty() && guest.stage() == LanStage::idle &&
           std::chrono::steady_clock::now() < deadline) {
        guest_error = search_launched_room(guest, "secret", {}, false);
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    OA_CHECK(guest.stage() >= LanStage::waiting);
    // A guest with the wrong password is refused while the host advertises.
    {
        LanRoom refused(false, guest_log);
        OA_CHECK(prepare_launched_room(
                     refused,
                     false,
                     "oa_joiner",
                     "0c0ffee0d15ea5e0",
                     "wrongpass",
                     "",
                     refused_address,
                     host_address,
                     "",
                     {}
        )
                     .empty());
        const auto wrong = search_launched_room(refused, "wrongpass", {}, true);
        OA_CHECK(wrong == "Wrong password for game");
        OA_CHECK(refused.stage() == LanStage::listed);
    }
    hosted = true;
    pump.join();
    OA_CHECK(guest_error.empty());
    if (!guest_error.empty())
        return;
    while (std::chrono::steady_clock::now() < deadline && host.stage() < LanStage::starting) {
        (void)advance_launched_room(host);
        (void)host.poll(true);
        (void)advance_launched_room(guest);
        (void)guest.poll(true);
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    OA_CHECK(host.stage() == LanStage::starting);
    OA_CHECK(guest.stage() >= LanStage::opening);
    // Both rooms play the host's rules, and each player has the launch's kingdom.
    constexpr const char* rules = "Kingdoms room rules units 250 tournament 1 watching 0\n";
    OA_CHECK(host_log.str().find(rules) != std::string::npos);
    OA_CHECK(guest_log.str().find(rules) != std::string::npos);
    for (const auto* room : {&host, &guest})
        OA_CHECK(room->info(0).side == 1 && room->info(1).side == 1);
    // The rules came before the room opened; none is taken afterwards.
    OA_CHECK(!host.launch_rules(live) && !guest.launch_rules(live));
    live = {};
}

/// Both players of a room seat computer players. Each machine runs its own, and
/// every machine sees the same four players, in two groups, one for each machine.
void two_players_seat_computers() {
    using oa::kingdoms::app::RowClick;
    using oa::kingdoms::ui::screens_skirmish::ComputerNames;
    const auto address = oa::kingdoms::app::tests::loopback_address;
    std::ostringstream host_log;
    std::ostringstream guest_log;
    LanRoom host(true, host_log);
    LanRoom guest(false, guest_log);
    ComputerNames host_names;
    ComputerNames guest_names;
    OA_CHECK(host.name("Ada", "Quartet") && guest.name("Bea", "Quartet"));
    OA_CHECK(host.addresses(address(97), "") && guest.addresses(address(98), address(97)));
    OA_CHECK(host.connect().empty());
    // The host answers from a thread of its own: the session's calls of the guest wait for it.
    std::mutex host_turn;
    std::string host_error;
    std::atomic<bool> stop{};
    std::thread pump([&] {
        while (!stop) {
            {
                const std::scoped_lock turn(host_turn);
                if (host_error.empty())
                    host_error = host.poll(true);
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }
    });
    std::string guest_error;
    const auto until = [&](const char* what, auto reached) {
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(20);
        while (std::chrono::steady_clock::now() < deadline && guest_error.empty()) {
            guest_error = guest.poll(true);
            {
                const std::scoped_lock turn(host_turn);
                if (reached())
                    return true;
                if (!host_error.empty())
                    break;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }
        std::fprintf(
            stderr,
            "%s did not happen: host '%s', guest '%s'\n%s\n%s\n",
            what,
            host_error.c_str(),
            guest_error.c_str(),
            host_log.str().c_str(),
            guest_log.str().c_str()
        );
        return false;
    };
    const auto on_host = [&](auto act) {
        const std::scoped_lock turn(host_turn);
        return act();
    };
    // The host is ready once every guest is, the guest once the room has settled.
    const auto settled = [&](uint32_t count) {
        return host.stage() == LanStage::ready && host.game().player_count == count &&
               guest.stage() == LanStage::ready && guest.game().player_count == count;
    };
    const auto open = [&](uint32_t count) {
        return host.stage() == LanStage::seated && host.game().player_count == count &&
               guest.stage() == LanStage::seated && guest.game().player_count == count;
    };
    const auto play_through = [&] {
        for (int attempt = 0; attempt < 20 && !guest.selection(); ++attempt)
            if (!guest.search().empty())
                return false;
        if (!guest.selection() || !guest.connect().empty())
            return false;
        if (!until("the first two players", [&] { return open(2); }))
            return false;
        // Rows with a person do not change, and neither does a row past the last seat.
        OA_CHECK(guest.click_name(0, guest_names) == RowClick::none);
        OA_CHECK(guest.click_name(1, guest_names) == RowClick::none);
        OA_CHECK(guest.click_name(8, guest_names) == RowClick::none);

        OA_CHECK(on_host([&] { return host.click_name(2, host_names); }) == RowClick::changed);
        if (!until("the host's computer player", [&] { return open(3); }))
            return false;
        OA_CHECK(on_host([&] { return host.own_seat(2); }));
        OA_CHECK(!guest.own_seat(2));
        // The host's unit limit reaches the guest. No computer player lowers it, whoever
        // runs it: both games are this engine.
        OA_CHECK(on_host([&] { return host.choose_units(1500); }).empty());
        if (!until("the host's unit limit", [&] { return guest.settings().unit_modulus == 1500; }))
            return false;
        // The guest cannot remove or change a computer player of the host.
        OA_CHECK(guest.click_name(2, guest_names) == RowClick::none);
        const auto before = guest.info(2).side;
        OA_CHECK(guest.choose_side(static_cast<uint8_t>(before + 1), 2).empty());
        OA_CHECK(guest.info(2).side == before);

        // A guest who is ready no longer is once it has seated a computer player.
        OA_CHECK(guest.toggle_guest_ready().empty());
        if (!until("the ready guest", [&] { return settled(3); }))
            return false;
        OA_CHECK(guest.click_name(3, guest_names) == RowClick::changed);
        if (!until("the guest's computer player", [&] { return open(4); }))
            return false;
        OA_CHECK(guest.own_seat(3));
        OA_CHECK(!on_host([&] { return host.own_seat(3); }));
        OA_CHECK(on_host([&] { return host.unit_ceiling(); }) == 1500);
        OA_CHECK(on_host([&] { return host.settings().unit_modulus; }) == 1500);

        // Its side and team belong to the guest, and the host sees them change.
        OA_CHECK(guest.choose_side(2, 3).empty());
        OA_CHECK(guest.choose_team(1, 3).empty());
        if (!until("the computer player's side and team", [&] {
                return open(4) && host.info(3).side == 2 && host.seat_team(3) == 1;
            }))
            return false;

        // The name of an own computer player removes it. Its row can be used again.
        OA_CHECK(guest.click_name(3, guest_names) == RowClick::changed);
        if (!until("the computer player's leave", [&] { return open(3); }))
            return false;
        OA_CHECK(!guest.game().players[3].occupied);
        OA_CHECK(guest.click_name(3, guest_names) == RowClick::changed);
        if (!until("the next computer player", [&] { return open(4); }))
            return false;

        OA_CHECK(guest.toggle_guest_ready().empty());
        if (!until("the settled room", [&] { return settled(4); }))
            return false;
        // Only people say that they are ready, so a computer's mark is not compared.
        const auto roster = [](const std::ostringstream& log) {
            auto lines = last_roster(log.str());
            for (auto& line : lines)
                if (line.starts_with("AI:"))
                    line.resize(line.find(" ready "));
            return lines;
        };
        const auto rows = roster(guest_log);
        OA_CHECK(rows.size() == 4);
        OA_CHECK(on_host([&] { return roster(host_log); }) == rows);
        const std::regex row(
            "^(\\S+) id \\d+ host \\d colour (\\d+) group (\\d+)( ready 0| ready 1)?$"
        );
        std::set<std::string> colours;
        std::map<std::string, std::set<std::string>> machines;
        for (const auto& line : rows) {
            std::smatch found;
            OA_CHECK(std::regex_match(line, found, row));
            colours.insert(found[2]);
            machines[found[3]].insert(found[1]);
        }
        OA_CHECK(colours.size() == 4);
        OA_CHECK(machines.size() == 2);
        std::set<std::set<std::string>> shared;
        for (const auto& [group, members] : machines)
            shared.insert(members);
        OA_CHECK((shared == std::set<std::set<std::string>>{{"Ada", "AI:Ada"}, {"Bea", "AI:Bea"}}));

        return on_host([&] { return host.start_host(); });
    };
    OA_CHECK(play_through());
    stop = true;
    pump.join();
}

/// A guest that gives the other players another address, as one inside a
/// container must, announces its player at that address.
void guest_announces_the_advertised_address() {
    const auto pid = static_cast<unsigned>(::getpid());
    const auto address = [&](int base) {
        return std::array<uint8_t, 4>{
            127,
            static_cast<uint8_t>(base),
            static_cast<uint8_t>((pid >> 8) & 255),
            static_cast<uint8_t>(pid & 255)
        };
    };
    const auto text = [](const std::array<uint8_t, 4>& ip) {
        return std::to_string(ip[0]) + "." + std::to_string(ip[1]) + "." + std::to_string(ip[2]) +
               "." + std::to_string(ip[3]);
    };
    const auto given = address(92);
    std::ostringstream host_log;
    std::ostringstream guest_log;
    LanRoom host(true, host_log);
    LanRoom guest(false, guest_log);
    OA_CHECK(host.addresses(text(address(91)), ""));
    OA_CHECK(guest.addresses(text(address(93)), text(address(91))));
    OA_CHECK(!guest.advertise("not an address"));
    OA_CHECK(guest.advertise(text(given)));
    OA_CHECK(host.connect().empty());
    std::atomic<bool> stop{};
    std::thread pump([&] {
        while (!stop && host.poll(true).empty())
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
    });
    for (int attempt = 0; attempt < 20 && !guest.selection(); ++attempt)
        if (!guest.search().empty())
            break;
    OA_CHECK(guest.selection() != nullptr);
    OA_CHECK(guest.connect().empty());
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
    while (std::chrono::steady_clock::now() < deadline && guest.stage() < LanStage::opening &&
           guest.poll(true).empty())
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    stop = true;
    pump.join();
    OA_CHECK(!guest.advertise(""));
    const auto own = guest.game().players[0].directplay_id;
    const auto announced = oa::kingdoms::app::LoadProbe::player_address(guest, own);
    if (announced != given)
        std::fprintf(stderr, "the guest announces itself at %s\n", text(announced).c_str());
    OA_CHECK(announced == given);
}
#endif

} // namespace

int main() {
    names_fit_the_short_name();
    the_recording_line_is_told_once();
#if defined(__linux__)
    launched_room_reaches_the_start();
    four_players_settle_the_room();
    two_players_seat_computers();
    guest_announces_the_advertised_address();
#else
    std::puts("Four rooms need four loopback addresses, which only Linux routes by default.");
#endif
    return oa::test::check_exit_status();
}
