// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Four players settle one battle room over loopback. Each room runs on a
// thread of its own and binds an address of its own in 127.0.0.0/8, which
// only Linux routes without configuration.

#include "lan.hpp"

#include "oa/test/check.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cstdio>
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

#if defined(__linux__)
constexpr std::size_t players = 4;
constexpr std::array<const char*, players> names{"Ada", "Bea", "Cy", "Di"};

/// What one room printed, and how far it got.
struct Machine {
    std::ostringstream log;
    std::string error;
    std::string address;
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
    if (auto error = room.connect(); !error.empty()) {
        stop_with(machine, error);
        return;
    }
    bool toggled = false;
    while (!stop) {
        if (auto error = room.poll(true); !error.empty()) {
            // Once the check is over, the rooms close one by one and the
            // others see their players leave.
            if (!stop)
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
    }
}

void four_players_settle_the_room() {
    const auto pid = static_cast<unsigned>(::getpid());
    std::array<Machine, players> machines{};
    for (std::size_t i = 0; i < players; ++i)
        machines[i].address = "127." + std::to_string(81 + i) + "." +
                              std::to_string((pid >> 8) & 255) + "." + std::to_string(pid & 255);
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
#if defined(__linux__)
    four_players_settle_the_room();
    guest_announces_the_advertised_address();
#else
    std::puts("Four rooms need four loopback addresses, which only Linux routes by default.");
#endif
    return oa::test::check_exit_status();
}
