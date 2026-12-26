// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Four players settle one battle room over loopback. Each room runs on a
// thread of its own and binds an address of its own in 127.0.0.0/8, which
// only Linux routes without configuration.

#include "loopback_address.hpp"
#include "lan.hpp"

#include "oa/data/mod_profile.hpp"
#include "oa/data/mutators/choice.hpp"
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
#include <latch>
#include <map>
#include <mutex>
#include <regex>
#include <set>
#include <span>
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
using oa::kingdoms::app::LoadProbe;

/// A room takes every name a Boneyards account can have: sixteen characters,
/// and seventeen are refused.
void names_are_as_long_as_an_accounts() {
    std::ostringstream log;
    LanRoom room(true, log);
    OA_CHECK(!room.name("Seventeen-letters", ""));
    OA_CHECK(room.name("Sixteen--letters", "Quartet"));
}

/// The host can begin loading before a guest has the other guests' settings.
void guest_keeps_early_load_state() {
    std::ostringstream log;
    LanRoom guest(false, log);
    LoadProbe::arm(guest, 2, 1);
    LoadProbe::reach(guest, LanStage::seated);
    LoadProbe::feed(guest, std::array<uint8_t, 3>{0x26, 0x00, 0x01});
    OA_CHECK(LoadProbe::dispatch(guest));
    const auto& host = guest.game().players[guest.host_seat()];
    OA_CHECK(host.load_state == 0 && host.load_flag == 1);
    OA_CHECK(guest.stage() == LanStage::seated);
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

/// Holds a room open until every room is done: the rooms that stay settle again without
/// the one that closes.
struct LeaveTogether {
    std::latch& done;

    ~LeaveTogether() { done.arrive_and_wait(); }
};

/// Polls one room until every room has settled with all four players.
void play(
    Machine& machine,
    std::size_t index,
    const std::string& host,
    std::atomic<bool>& stop,
    std::latch& done
) {
    const bool hosting = index == 0;
    LanRoom room(hosting, machine.log);
    const LeaveTogether leave{done};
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
    std::latch done(static_cast<std::ptrdiff_t>(players));
    threads.emplace_back(
        play, std::ref(machines[0]), 0, machines[0].address, std::ref(stop), std::ref(done)
    );
    std::this_thread::sleep_for(std::chrono::seconds(1));
    for (std::size_t i = 1; i < players; ++i) {
        threads.emplace_back(
            play, std::ref(machines[i]), i, machines[0].address, std::ref(stop), std::ref(done)
        );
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
    bool guest_differs = true;
    bool host_differs = true;
    guest.set_loadout(nullptr, {}, {}, [&] { return guest_differs; });
    host.set_loadout(nullptr, {}, {}, [&] { return host_differs; });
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
    // A ready guest can still hold back Play. The host learns the name
    // from the roster, and a fresh Ready after repair clears the warning.
    while (std::chrono::steady_clock::now() < deadline && host.stage() < LanStage::ready) {
        OA_CHECK(host.poll(true).empty());
        OA_CHECK(advance_launched_room(guest).empty());
        OA_CHECK(guest.poll(true).empty());
    }
    OA_CHECK(host.stage() == LanStage::ready);
    OA_CHECK(!host.may_start() && !host.start_host());
    uint32_t seat{};
    std::string line;
    OA_CHECK(host.take_chat(seat, line) && line.starts_with("oa_joiner's game files differ"));
    guest_differs = false;
    OA_CHECK(guest.toggle_guest_ready().empty());
    OA_CHECK(guest.toggle_guest_ready().empty());
    while (std::chrono::steady_clock::now() < deadline && !host.may_start()) {
        OA_CHECK(host.poll(true).empty());
        OA_CHECK(guest.poll(true).empty());
    }
    OA_CHECK(host.may_start() && !host.start_host());
    OA_CHECK(host.take_chat(seat, line) && line.starts_with("Your game files differ"));
    host_differs = false;
    while (std::chrono::steady_clock::now() < deadline && host.stage() < LanStage::starting) {
        (void)advance_launched_room(host);
        (void)host.poll(true);
        (void)advance_launched_room(guest);
        (void)guest.poll(true);
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    OA_CHECK(host.stage() == LanStage::starting);
    OA_CHECK(guest.stage() >= LanStage::opening);
    // The room takes the first fifteen characters of the launch's session name.
    OA_CHECK(
        guest_log.str().find("Kingdoms game 15 0c0ffee0d15ea5e 7 oa_host 15 abnar's terrace") !=
        std::string::npos
    );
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

// Reference cases, generated: set vwvsgxjjjz, 16 cases. Do not edit by hand.
enum HostedRoomBuffer : int8_t { hosted_room_game, hosted_room_info_block };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct HostedRoomRef {
    int8_t buffer{};
    int64_t offset{};
};

struct HostedRoomCase {
    const char* name{};
    uint32_t launched{};
    uint32_t creon{};
    uint8_t game_slot{};
    HostedRoomRef game_info{};
    uint32_t game_places{};
    uint8_t info_block_flags_hi{};
    HostedRoomRef owner{};
    int32_t player_limit{};
    bool player_limit_written{};
    int32_t player_limit_after{};
    /// Index into hosted_room_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into hosted_room_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr HostedRoomCase hosted_room_cases[] = {
    {"limit",
     1u,
     0u,
     0u,
     {hosted_room_info_block, 0},
     8u,
     8u,
     {hosted_room_game, 0},
     0,
     false,
     0,
     0,
     3,
     0,
     4},
    {"limit",
     1u,
     0u,
     0u,
     {hosted_room_info_block, 0},
     8u,
     8u,
     {hosted_room_game, 0},
     1,
     false,
     0,
     3,
     3,
     4,
     4},
    {"limit",
     1u,
     0u,
     0u,
     {hosted_room_info_block, 0},
     8u,
     8u,
     {hosted_room_game, 0},
     2,
     false,
     0,
     6,
     4,
     8,
     4},
    {"limit",
     1u,
     0u,
     0u,
     {hosted_room_info_block, 0},
     8u,
     8u,
     {hosted_room_game, 0},
     3,
     false,
     0,
     10,
     4,
     12,
     4},
    {"limit",
     1u,
     0u,
     0u,
     {hosted_room_info_block, 0},
     8u,
     8u,
     {hosted_room_game, 0},
     4,
     false,
     0,
     14,
     4,
     16,
     4},
    {"limit",
     1u,
     0u,
     0u,
     {hosted_room_info_block, 0},
     8u,
     8u,
     {hosted_room_game, 0},
     6,
     false,
     0,
     18,
     4,
     20,
     4},
    {"limit",
     1u,
     0u,
     0u,
     {hosted_room_info_block, 0},
     8u,
     8u,
     {hosted_room_game, 0},
     7,
     false,
     0,
     22,
     4,
     24,
     4},
    {"limit",
     1u,
     0u,
     0u,
     {hosted_room_info_block, 0},
     8u,
     8u,
     {hosted_room_game, 0},
     8,
     false,
     0,
     26,
     4,
     28,
     4},
    {"limit",
     1u,
     0u,
     0u,
     {hosted_room_info_block, 0},
     8u,
     8u,
     {hosted_room_game, 0},
     10,
     false,
     0,
     30,
     4,
     32,
     4},
    {"limit",
     1u,
     0u,
     0u,
     {hosted_room_info_block, 0},
     8u,
     8u,
     {hosted_room_game, 0},
     -1,
     false,
     0,
     34,
     3,
     36,
     4},
    {"not a launched battle",
     1u,
     0u,
     0u,
     {hosted_room_info_block, 0},
     8u,
     8u,
     {hosted_room_game, 0},
     3,
     false,
     0,
     37,
     3,
     40,
     4},
    {"creon allowed",
     1u,
     1u,
     0u,
     {hosted_room_info_block, 0},
     8u,
     0u,
     {hosted_room_game, 0},
     2,
     false,
     0,
     40,
     4,
     44,
     4},
    {"creon allowed again",
     1u,
     1u,
     0u,
     {hosted_room_info_block, 0},
     8u,
     8u,
     {hosted_room_game, 0},
     2,
     false,
     0,
     44,
     3,
     48,
     4},
    {"creon refused",
     1u,
     0u,
     0u,
     {hosted_room_info_block, 0},
     8u,
     0u,
     {hosted_room_game, 0},
     2,
     false,
     0,
     47,
     3,
     52,
     4},
    {"other bits kept",
     1u,
     0u,
     0u,
     {hosted_room_info_block, 0},
     8u,
     31u,
     {hosted_room_game, 0},
     2,
     false,
     0,
     50,
     4,
     56,
     4},
    {"other bits kept",
     1u,
     1u,
     0u,
     {hosted_room_info_block, 0},
     8u,
     20u,
     {hosted_room_game, 0},
     2,
     false,
     0,
     54,
     4,
     60,
     4},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct HostedRoomChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr HostedRoomChange hosted_room_changes[] = {
    {hosted_room_info_block, 135, 0x01}, {hosted_room_info_block, 153, 0x10},
    {hosted_room_info_block, 155, 0x00}, {hosted_room_info_block, 135, 0x01},
    {hosted_room_info_block, 153, 0x10}, {hosted_room_info_block, 155, 0x00},
    {hosted_room_game, 97252, 0x02},     {hosted_room_info_block, 135, 0x01},
    {hosted_room_info_block, 153, 0x10}, {hosted_room_info_block, 155, 0x00},
    {hosted_room_game, 97252, 0x03},     {hosted_room_info_block, 135, 0x01},
    {hosted_room_info_block, 153, 0x10}, {hosted_room_info_block, 155, 0x00},
    {hosted_room_game, 97252, 0x04},     {hosted_room_info_block, 135, 0x01},
    {hosted_room_info_block, 153, 0x10}, {hosted_room_info_block, 155, 0x00},
    {hosted_room_game, 97252, 0x06},     {hosted_room_info_block, 135, 0x01},
    {hosted_room_info_block, 153, 0x10}, {hosted_room_info_block, 155, 0x00},
    {hosted_room_game, 97252, 0x06},     {hosted_room_info_block, 135, 0x01},
    {hosted_room_info_block, 153, 0x10}, {hosted_room_info_block, 155, 0x00},
    {hosted_room_game, 97252, 0x06},     {hosted_room_info_block, 135, 0x01},
    {hosted_room_info_block, 153, 0x10}, {hosted_room_info_block, 155, 0x00},
    {hosted_room_game, 97252, 0x06},     {hosted_room_info_block, 135, 0x01},
    {hosted_room_info_block, 153, 0x10}, {hosted_room_info_block, 155, 0x00},
    {hosted_room_info_block, 135, 0x01}, {hosted_room_info_block, 153, 0x10},
    {hosted_room_info_block, 155, 0x00}, {hosted_room_info_block, 135, 0x01},
    {hosted_room_info_block, 153, 0x10}, {hosted_room_info_block, 155, 0x00},
    {hosted_room_game, 97252, 0x02},     {hosted_room_info_block, 135, 0x01},
    {hosted_room_info_block, 153, 0x10}, {hosted_room_info_block, 155, 0x08},
    {hosted_room_game, 97252, 0x02},     {hosted_room_info_block, 135, 0x01},
    {hosted_room_info_block, 153, 0x10}, {hosted_room_game, 97252, 0x02},
    {hosted_room_info_block, 135, 0x01}, {hosted_room_info_block, 153, 0x10},
    {hosted_room_game, 97252, 0x02},     {hosted_room_info_block, 135, 0x01},
    {hosted_room_info_block, 153, 0x10}, {hosted_room_info_block, 155, 0x17},
    {hosted_room_game, 97252, 0x02},     {hosted_room_info_block, 135, 0x01},
    {hosted_room_info_block, 153, 0x10}, {hosted_room_info_block, 155, 0x1c},
};

enum HostedRoomCalled : uint8_t {
    hosted_room_calls_online,
    hosted_room_calls_describe,
    hosted_room_calls_create,
    hosted_room_calls_start
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct HostedRoomCall {
    HostedRoomCalled called{};
    uint8_t argument_count{};
    HostedRoomRef arguments[7]{};
    HostedRoomRef result{};
};

inline constexpr HostedRoomCall hosted_room_calls[] = {
    {hosted_room_calls_online, 0, {}, {-1, 1}},
    {hosted_room_calls_describe, 2, {{-2, 0}, {-2, 0}}, {-1, 0}},
    {hosted_room_calls_create,
     7,
     {{hosted_room_game, 95848}, {-2, 0}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {hosted_room_calls_start, 0, {}, {-1, 0}},
    {hosted_room_calls_online, 0, {}, {-1, 1}},
    {hosted_room_calls_describe, 2, {{-2, 0}, {-2, 0}}, {-1, 0}},
    {hosted_room_calls_create,
     7,
     {{hosted_room_game, 95848}, {-2, 0}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {hosted_room_calls_start, 0, {}, {-1, 0}},
    {hosted_room_calls_online, 0, {}, {-1, 1}},
    {hosted_room_calls_describe, 2, {{-2, 0}, {-2, 0}}, {-1, 0}},
    {hosted_room_calls_create,
     7,
     {{hosted_room_game, 95848}, {-2, 0}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {hosted_room_calls_start, 0, {}, {-1, 0}},
    {hosted_room_calls_online, 0, {}, {-1, 1}},
    {hosted_room_calls_describe, 2, {{-2, 0}, {-2, 0}}, {-1, 0}},
    {hosted_room_calls_create,
     7,
     {{hosted_room_game, 95848}, {-2, 0}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {hosted_room_calls_start, 0, {}, {-1, 0}},
    {hosted_room_calls_online, 0, {}, {-1, 1}},
    {hosted_room_calls_describe, 2, {{-2, 0}, {-2, 0}}, {-1, 0}},
    {hosted_room_calls_create,
     7,
     {{hosted_room_game, 95848}, {-2, 0}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {hosted_room_calls_start, 0, {}, {-1, 0}},
    {hosted_room_calls_online, 0, {}, {-1, 1}},
    {hosted_room_calls_describe, 2, {{-2, 0}, {-2, 0}}, {-1, 0}},
    {hosted_room_calls_create,
     7,
     {{hosted_room_game, 95848}, {-2, 0}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {hosted_room_calls_start, 0, {}, {-1, 0}},
    {hosted_room_calls_online, 0, {}, {-1, 1}},
    {hosted_room_calls_describe, 2, {{-2, 0}, {-2, 0}}, {-1, 0}},
    {hosted_room_calls_create,
     7,
     {{hosted_room_game, 95848}, {-2, 0}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {hosted_room_calls_start, 0, {}, {-1, 0}},
    {hosted_room_calls_online, 0, {}, {-1, 1}},
    {hosted_room_calls_describe, 2, {{-2, 0}, {-2, 0}}, {-1, 0}},
    {hosted_room_calls_create,
     7,
     {{hosted_room_game, 95848}, {-2, 0}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {hosted_room_calls_start, 0, {}, {-1, 0}},
    {hosted_room_calls_online, 0, {}, {-1, 1}},
    {hosted_room_calls_describe, 2, {{-2, 0}, {-2, 0}}, {-1, 0}},
    {hosted_room_calls_create,
     7,
     {{hosted_room_game, 95848}, {-2, 0}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {hosted_room_calls_start, 0, {}, {-1, 0}},
    {hosted_room_calls_online, 0, {}, {-1, 1}},
    {hosted_room_calls_describe, 2, {{-2, 0}, {-2, 0}}, {-1, 0}},
    {hosted_room_calls_create,
     7,
     {{hosted_room_game, 95848}, {-2, 0}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {hosted_room_calls_start, 0, {}, {-1, 0}},
    {hosted_room_calls_online, 0, {}, {-1, 0}},
    {hosted_room_calls_describe, 2, {{-2, 0}, {-2, 0}}, {-1, 0}},
    {hosted_room_calls_create,
     7,
     {{hosted_room_game, 95848}, {-2, 0}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {hosted_room_calls_start, 0, {}, {-1, 0}},
    {hosted_room_calls_online, 0, {}, {-1, 1}},
    {hosted_room_calls_describe, 2, {{-2, 0}, {-2, 0}}, {-1, 0}},
    {hosted_room_calls_create,
     7,
     {{hosted_room_game, 95848}, {-2, 0}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {hosted_room_calls_start, 0, {}, {-1, 0}},
    {hosted_room_calls_online, 0, {}, {-1, 1}},
    {hosted_room_calls_describe, 2, {{-2, 0}, {-2, 0}}, {-1, 0}},
    {hosted_room_calls_create,
     7,
     {{hosted_room_game, 95848}, {-2, 0}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {hosted_room_calls_start, 0, {}, {-1, 0}},
    {hosted_room_calls_online, 0, {}, {-1, 1}},
    {hosted_room_calls_describe, 2, {{-2, 0}, {-2, 0}}, {-1, 0}},
    {hosted_room_calls_create,
     7,
     {{hosted_room_game, 95848}, {-2, 0}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {hosted_room_calls_start, 0, {}, {-1, 0}},
    {hosted_room_calls_online, 0, {}, {-1, 1}},
    {hosted_room_calls_describe, 2, {{-2, 0}, {-2, 0}}, {-1, 0}},
    {hosted_room_calls_create,
     7,
     {{hosted_room_game, 95848}, {-2, 0}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {hosted_room_calls_start, 0, {}, {-1, 0}},
    {hosted_room_calls_online, 0, {}, {-1, 1}},
    {hosted_room_calls_describe, 2, {{-2, 0}, {-2, 0}}, {-1, 0}},
    {hosted_room_calls_create,
     7,
     {{hosted_room_game, 95848}, {-2, 0}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {hosted_room_calls_start, 0, {}, {-1, 0}},
};
// End of reference cases vwvsgxjjjz.

/// A launched host advertises a place for each player of the launch, and
/// Creon only when the launch allows the race.
void launched_room_advertises_its_launch() {
    constexpr uint32_t places_at = 97252, flags_hi_at = 155;
    constexpr uint8_t creon = 8;
    auto& live = *oa::kingdoms::netgame::launch::net_get_online_launch_block();
    const auto host_address = oa::kingdoms::app::tests::loopback_address(97);
    const auto guest_address = oa::kingdoms::app::tests::loopback_address(98);
    for (const HostedRoomCase& c : hosted_room_cases) {
        uint32_t places = c.game_places;
        uint8_t flags_hi = c.info_block_flags_hi;
        for (const auto& change :
             std::span(hosted_room_changes).subspan(c.first_change, c.change_count)) {
            if (change.buffer == hosted_room_game && change.offset == places_at)
                places = change.value;
            else if (change.buffer == hosted_room_info_block && change.offset == flags_hi_at)
                flags_hi = change.value;
        }
        const bool launched = hosted_room_calls[c.first_call].result.offset != 0;
        live = {};
        live.from_service = launched;
        live.player_limit = c.player_limit;
        live.race_cr = c.creon == 0;
        std::ostringstream log;
        LanRoom host(true, log);
        LanRoom guest(false, log);
        LoadProbe::info(host, 0).flags_hi = c.info_block_flags_hi;
        OA_CHECK(prepare_launched_room(
                     host, true, "oa_host", "0c0ffee0d15ea5e0", "", "", host_address, "", "", {}
        )
                     .empty());
        OA_CHECK(prepare_launched_room(
                     guest,
                     false,
                     "oa_joiner",
                     "0c0ffee0d15ea5e0",
                     "",
                     "",
                     guest_address,
                     host_address,
                     "",
                     {}
        )
                     .empty());
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
        while (!guest.selection() && std::chrono::steady_clock::now() < deadline) {
            OA_CHECK(host.poll(true).empty());
            OA_CHECK(guest.search(false).empty());
        }
        OA_CHECK(guest.selection() != nullptr);
        if (guest.selection() == nullptr)
            break;
        // The list keeps the places of a game where its players would be.
        OA_CHECK(guest.selection()->current_players == places);
        if (launched)
            OA_CHECK((guest.selection()->description.flags_hi & creon) == (flags_hi & creon));
    }
    live = {};
}

/// A host who is alone chooses another map, and a player who searches after
/// that sees it in the list and joins it. A player given the game's name finds
/// it on any map; one given only a map sees no game on another.
void a_listed_game_shows_its_new_map() {
    const auto address = oa::kingdoms::app::tests::loopback_address;
    const std::vector<std::string> maps{"abnar's terrace", "Two Castles"};
    std::ostringstream log;
    LanRoom host(true, log);
    OA_CHECK(host.name("Ada", "Quartet") && host.addresses(address(102), ""));
    OA_CHECK(host.connect(maps).empty());
    const auto listed = [&](LanRoom& guest) {
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(4);
        while (!guest.selection() && std::chrono::steady_clock::now() < deadline) {
            OA_CHECK(host.poll(true).empty() && guest.search(false).empty());
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }
        return guest.selection() ? std::string(guest.selection()->map) : std::string("nothing");
    };
    LanRoom early(false, log);
    OA_CHECK(early.addresses(address(103), address(102)));
    OA_CHECK(listed(early) == "abnar's terrace");
    OA_CHECK(host.choose_map("Two Castles").empty());
    OA_CHECK(host.stage() == LanStage::waiting);

    LanRoom guest(false, log);
    OA_CHECK(guest.addresses(address(104), address(102)));
    OA_CHECK(listed(guest) == "two castles");
    LanRoom named(false, log);
    OA_CHECK(named.name("", "Quartet") && named.battle_map("abnar's terrace"));
    OA_CHECK(named.addresses(address(105), address(102)));
    OA_CHECK(listed(named) == "two castles");
    LanRoom elsewhere(false, log);
    OA_CHECK(elsewhere.battle_map("abnar's terrace"));
    OA_CHECK(elsewhere.addresses(address(106), address(102)));
    OA_CHECK(listed(elsewhere) == "nothing");

    // Joining waits for the host's answers, which come from a thread of its own.
    std::atomic<bool> stop{};
    std::thread pump([&] {
        while (!stop && host.poll(true).empty())
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
    });
    OA_CHECK(guest.connect(maps).empty());
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
    while (std::chrono::steady_clock::now() < deadline && guest.stage() < LanStage::seated &&
           guest.poll(true).empty())
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    stop = true;
    pump.join();
    OA_CHECK(guest.stage() == LanStage::seated);
    OA_CHECK(std::string(guest.host_info().map_name) == "two castles");
}

/// Two players whose names are alike in their first twelve letters share a room:
/// each reads both names whole and knows the other for an Open Annihilation
/// machine, and the list shows as much of the host's as the original game's has
/// a field for.
void long_names_are_read_whole(std::string_view host_name, std::string_view guest_name) {
    const auto address = oa::kingdoms::app::tests::loopback_address;
    std::ostringstream log;
    std::ostringstream guest_log;
    LanRoom host(true, log);
    LanRoom guest(false, guest_log);
    OA_CHECK(host.name(host_name, "Quartet") && host.addresses(address(122), ""));
    OA_CHECK(guest.name(guest_name, "Quartet") && guest.addresses(address(123), address(122)));
    OA_CHECK(host.connect().empty());
    std::atomic<bool> stop{};
    std::thread pump([&] {
        while (!stop && host.poll(true).empty())
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
    });
    for (int attempt = 0; attempt < 20 && !guest.selection(); ++attempt)
        if (!guest.search().empty())
            break;
    OA_CHECK(guest.selection() != nullptr);
    if (guest.selection())
        OA_CHECK(std::string(guest.selection()->host) == host_name.substr(0, 15));
    OA_CHECK(guest.connect().empty());
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
    while (std::chrono::steady_clock::now() < deadline && guest.stage() < LanStage::seated &&
           guest.poll(true).empty())
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    // The host may be a message behind the guest.
    std::this_thread::sleep_for(std::chrono::milliseconds(200));
    stop = true;
    pump.join();
    OA_CHECK(guest.stage() == LanStage::seated);
    OA_CHECK(guest.player_name(0) == guest_name && guest.player_name(1) == host_name);
    OA_CHECK(host.player_name(0) == host_name && host.player_name(1) == guest_name);
    for (const auto* told : {&log, &guest_log})
        OA_CHECK(told->str().find("Kingdoms peer runs Open Annihilation") != std::string::npos);
}

/// One room of a scripted launch, driven on a thread of its own.
struct LaunchedMachine {
    std::ostringstream log;
    std::string address;
    std::string error;
    std::atomic<LanStage> stage{LanStage::idle};
    std::atomic<int> seated{};
};

/// Takes one launched room toward its battle until told to stop. The room
/// closes once every other one has stopped too, so none sees another leave.
void run_launched_room(
    LaunchedMachine& machine,
    const char* name,
    bool hosting,
    const std::string& host_address,
    const std::atomic<bool>& stop,
    std::latch& stopped
) {
    LanRoom room(hosting, machine.log);
    machine.error = prepare_launched_room(
        room, hosting, name, "0c0ffee0d15ea5e0", "", "", machine.address, host_address, "", {}
    );
    while (machine.error.empty() && !stop) {
        if (room.stage() == LanStage::idle)
            machine.error = search_launched_room(room, "", {}, false);
        else if (machine.error = advance_launched_room(room); machine.error.empty())
            machine.error = room.poll(true);
        machine.seated = static_cast<int>(room.game().player_count);
        machine.stage = room.stage();
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    stopped.arrive_and_wait();
}

/// A scripted host whose launch is for three players waits for the third,
/// with its first guest seated and ready.
void launched_room_waits_for_its_players() {
    auto& live = *oa::kingdoms::netgame::launch::net_get_online_launch_block();
    live.from_service = 1;
    live.player_limit = 3;
    constexpr std::array<const char*, 3> named{"oa_host", "oa_joiner", "oa_third"};
    std::array<LaunchedMachine, 3> machines;
    for (std::size_t i = 0; i < machines.size(); ++i)
        machines[i].address = oa::kingdoms::app::tests::loopback_address(static_cast<int>(99 + i));
    LaunchedMachine& host = machines[0];
    std::atomic<bool> stop{};
    std::latch stopped(static_cast<std::ptrdiff_t>(machines.size()));
    std::vector<std::thread> threads;
    const auto enter = [&](std::size_t i) {
        threads.emplace_back(
            run_launched_room,
            std::ref(machines[i]),
            named[i],
            i == 0,
            i == 0 ? std::string{} : host.address,
            std::cref(stop),
            std::ref(stopped)
        );
    };
    const auto until = [&](LanStage stage) {
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(20);
        while (host.stage < stage && std::chrono::steady_clock::now() < deadline)
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        return host.stage >= stage;
    };
    enter(0);
    enter(1);
    OA_CHECK(until(LanStage::ready));
    // Many times the few steps a ready host takes to start.
    std::this_thread::sleep_for(std::chrono::milliseconds(500));
    OA_CHECK(host.stage == LanStage::ready);
    OA_CHECK(host.seated == 2);
    enter(2);
    OA_CHECK(until(LanStage::starting));
    OA_CHECK(host.seated == 3);
    stop = true;
    for (auto& thread : threads)
        thread.join();
    for (const auto& machine : machines) {
        OA_CHECK(machine.error.empty());
        if (!machine.error.empty())
            std::fprintf(stderr, "%s\n%s\n", machine.error.c_str(), machine.log.str().c_str());
    }
    live = {};
}

/// A launch for three players leaves five of the eight rows without a place. Once the room is
/// full, the host's click on one of those closes it, and the next click opens it again. The places
/// come back with the rows, however many were closed.
void a_full_launched_room_closes_its_empty_rows() {
    using oa::kingdoms::app::RowClick;
    auto& live = *oa::kingdoms::netgame::launch::net_get_online_launch_block();
    live.from_service = 1;
    live.player_limit = 3;
    {
        std::ostringstream log;
        LanRoom host(true, log);
        const auto address = oa::kingdoms::app::tests::loopback_address(107);
        OA_CHECK(prepare_launched_room(
                     host, true, "oa_host", "0c0ffee0d15ea5e0", "", "", address, "", "", {}
        )
                     .empty());
        oa::kingdoms::ui::screens_skirmish::ComputerNames names;
        OA_CHECK(host.click_name(1, names) == RowClick::changed && host.computer(1));
        OA_CHECK(host.click_name(2, names) == RowClick::changed && host.computer(2));
        OA_CHECK(host.game().player_count == 3);
        for (const bool shut : {true, false})
            for (uint8_t row = 3; row < 8; ++row) {
                OA_CHECK(host.click_name(row, names) == RowClick::changed);
                OA_CHECK(host.closed(row) == shut && !host.computer(row));
                OA_CHECK(host.game().player_count == 3);
            }
        // A row given up is closed with its place. Opened again, it takes the third player.
        OA_CHECK(host.click_name(2, names) == RowClick::changed && host.closed(2));
        OA_CHECK(host.click_name(2, names) == RowClick::changed && !host.closed(2));
        OA_CHECK(host.click_name(3, names) == RowClick::changed && host.computer(3));
        OA_CHECK(host.game().player_count == 3);
    }
    live = {};
}

/// A host changes its room before anybody has joined, and the first guest finds it so.
/// The scores of an online battle fall due at every 61st step of its clock,
/// and never in a room of the local network.
void the_scores_of_an_online_battle_fall_due() {
    std::ostringstream log;
    LanRoom room(true, log);
    const auto due_after = [&](int most) {
        for (int step = 1; step <= most; ++step) {
            room.step_score_clock();
            if (room.take_scores_due()) {
                OA_CHECK(!room.take_scores_due());
                return step;
            }
        }
        return 0;
    };
    OA_CHECK(due_after(500) == 0);
    room.start_score_clock();
    OA_CHECK(due_after(500) == 61);
    OA_CHECK(due_after(500) == 61);
}

void a_lone_host_sets_up_its_room() {
    using oa::kingdoms::app::RowClick;
    using oa::kingdoms::ui::screens_skirmish::ComputerNames;
    const auto address = oa::kingdoms::app::tests::loopback_address;
    std::ostringstream host_log, guest_log;
    std::optional<LanRoom> hosted(std::in_place, true, host_log);
    std::optional<LanRoom> joined(std::in_place, false, guest_log);
    auto& host = *hosted;
    auto& guest = *joined;
    const std::vector<std::string> maps{"Two Castles"};
    ComputerNames names;
    OA_CHECK(host.name("Ada", "Alone") && guest.name("Join", "Alone"));
    OA_CHECK(host.addresses(address(95), "") && guest.addresses(address(96), address(95)));
    OA_CHECK(host.connect(maps).empty());
    // A press on an empty row seats a computer player, one on that closes the row and one on
    // a closed row opens it.
    OA_CHECK(host.click_name(1, names) == RowClick::changed);
    OA_CHECK(host.computer(1) && host.own_seat(1) && host.game().player_count == 2);
    OA_CHECK(!host.may_start());
    OA_CHECK(host.click_name(1, names) == RowClick::changed);
    OA_CHECK(host.closed(1) && !host.computer(1) && host.game().player_count == 1);
    OA_CHECK(host.click_name(1, names) == RowClick::changed);
    OA_CHECK(!host.closed(1) && host.game().player_count == 1);
    // Row 1 is closed again and row 2 has a computer player when the guest comes.
    OA_CHECK(host.click_name(1, names) == RowClick::changed);
    OA_CHECK(host.click_name(1, names) == RowClick::changed);
    OA_CHECK(host.click_name(2, names) == RowClick::changed);
    OA_CHECK(host.closed(1) && host.computer(2));
    const auto sight = host.settings().los_on;
    OA_CHECK(host.choose_rule("LineOfSight", sight == 0).empty());
    OA_CHECK((host.settings().los_on != 0) == (sight == 0));

    std::mutex host_turn;
    std::atomic<bool> stop{};
    std::string host_error;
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
    for (int attempt = 0; attempt < 20 && !guest.selection(); ++attempt)
        guest_error = guest.search();
    OA_CHECK(guest.selection() != nullptr && guest.name_player("Bea"));
    if (guest.selection() && guest_error.empty())
        guest_error = guest.connect(maps);
    const auto settles = [&](LanRoom& guest, uint32_t players) {
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(20);
        while (guest_error.empty() && std::chrono::steady_clock::now() < deadline) {
            guest_error = guest.poll(true);
            {
                const std::scoped_lock turn(host_turn);
                if (host.stage() == LanStage::seated && guest.stage() == LanStage::seated &&
                    host.game().player_count == players && guest.game().player_count == players)
                    return true;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }
        return false;
    };
    const bool settled = settles(guest, 3);
    // The host opens the row again and fills the room, then gives one row up. A guest can
    // take that one for a computer player of its own.
    const auto host_clicks = [&](uint8_t seat) {
        const std::scoped_lock turn(host_turn);
        return host.click_name(seat, names) == RowClick::changed;
    };
    ComputerNames guest_names;
    bool filled = settled;
    if (settled) {
        OA_CHECK(host_clicks(1));
        uint32_t players = 3;
        for (const uint8_t seat : {1, 4, 5, 6, 7}) {
            OA_CHECK(host_clicks(seat));
            filled = filled && settles(guest, ++players);
        }
        OA_CHECK(filled && host_clicks(7) && settles(guest, 7));
        uint8_t row = 0;
        while (row < OA_KINGDOMS_PLAYER_COUNT && guest.game().players[row].occupied)
            ++row;
        // The guest sees the closed row as empty. A click on it does nothing, also once the host
        // has picked another map.
        {
            const std::scoped_lock turn(host_turn);
            OA_CHECK(host.choose_map("Two Castles").empty());
        }
        const auto told = std::chrono::steady_clock::now() + std::chrono::seconds(20);
        while (std::string_view(guest.host_info().map_name) != "two castles" &&
               guest_error.empty() && std::chrono::steady_clock::now() < told)
            (void)settles(guest, 7);
        OA_CHECK(settles(guest, 7));
        OA_CHECK(guest.click_name(row, guest_names) == RowClick::none);
        OA_CHECK(guest.game().player_count == 7);
        OA_CHECK(host_clicks(7));
        // The guest hears a moment later that the row is open again.
        auto taken = RowClick::none;
        const auto open = std::chrono::steady_clock::now() + std::chrono::seconds(20);
        while (taken == RowClick::none && std::chrono::steady_clock::now() < open) {
            (void)settles(guest, 7);
            taken = guest.click_name(row, guest_names);
        }
        filled = taken == RowClick::changed && settles(guest, 8);
        OA_CHECK(guest.own_seat(row));
    }
    // The guest leaves with its computer player. The host keeps its room, its own computer
    // players and its settings, and the next guest takes the row.
    OA_CHECK(host.computer(2) && host.player_name(3) == "Bea" && !host.may_start());
    int computers = 0;
    for (uint8_t seat = 0; seat < OA_KINGDOMS_PLAYER_COUNT; ++seat)
        computers += guest.computer(seat);
    OA_CHECK(computers == 6);
    OA_CHECK((guest.settings().los_on != 0) == (sight == 0));
    joined.reset();
    const auto alone = [&] {
        const std::scoped_lock turn(host_turn);
        return host.stage() == LanStage::waiting || !host_error.empty();
    };
    for (int wait = 0; wait < 2000 && !alone(); ++wait)
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    {
        const std::scoped_lock turn(host_turn);
        OA_CHECK(host_error.empty() && host.stage() == LanStage::waiting);
        OA_CHECK(host.game().player_count == 6 && !host.may_start());
        OA_CHECK(!host.game().players[3].occupied && !host.closed(3));
        OA_CHECK(host.computer(1) && host.computer(6) && !host.computer(7));
        OA_CHECK((host.settings().los_on != 0) == (sight == 0));
    }
    joined.emplace(false, guest_log);
    guest_error.clear();
    OA_CHECK(guest.name("Join", "Alone") && guest.addresses(address(96), address(95)));
    for (int attempt = 0; attempt < 20 && !guest.selection(); ++attempt)
        guest_error = guest.search();
    OA_CHECK(guest.selection() != nullptr && guest.name_player("Cyd"));
    if (guest.selection() && guest_error.empty())
        guest_error = guest.connect(maps);
    const bool again = settles(guest, 7);
    OA_CHECK(again && host.player_name(3) == "Cyd");
    stop = true;
    pump.join();
    if (!settled || !filled || !again)
        std::fprintf(
            stderr,
            "host '%s', guest '%s'\n%s\n%s\n",
            host_error.c_str(),
            guest_error.c_str(),
            host_log.str().c_str(),
            guest_log.str().c_str()
        );
    OA_CHECK(settled && filled);
    // A host who leaves ends the room for its guest.
    hosted.reset();
    guest_error.clear();
    for (int wait = 0; wait < 2000 && guest_error.empty(); ++wait) {
        guest_error = guest.poll(true);
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    OA_CHECK(!guest_error.empty() && guest.creator_left());
}

/// The host puts a guest out of a room of three people. The guest is told, their computer
/// player goes with them and their row is free again, while the others stay. The next
/// guest takes the row and can be put out of it as well. No guest can put anybody out.
void a_host_puts_guests_out() {
    using oa::kingdoms::app::RowClick;
    using oa::kingdoms::ui::screens_skirmish::ComputerNames;
    const auto address = oa::kingdoms::app::tests::loopback_address;
    std::ostringstream host_log, guest_log;
    LanRoom host(true, host_log);
    ComputerNames names, guest_names;
    OA_CHECK(host.name("Ada", "Rejecting") && host.addresses(address(111), ""));
    OA_CHECK(host.connect().empty());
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
    const auto on_host = [&](auto act) {
        const std::scoped_lock turn(host_turn);
        return act();
    };
    // Each guest still in the room, and what ended the room for one who was put out.
    std::map<std::string, std::unique_ptr<LanRoom>> guests;
    std::map<std::string, std::string> ended;
    const auto until = [&](const char* what, auto reached) {
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(20);
        while (std::chrono::steady_clock::now() < deadline) {
            for (auto& [name, guest] : guests)
                if (ended[name].empty())
                    ended[name] = guest->poll(true);
            if (on_host([&] { return host_error.empty() && reached(); }))
                return true;
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }
        std::fprintf(stderr, "%s did not happen: host '%s'\n", what, host_error.c_str());
        for (const auto& [name, error] : ended)
            std::fprintf(stderr, "%s '%s'\n", name.c_str(), error.c_str());
        std::fprintf(stderr, "%s\n%s\n", host_log.str().c_str(), guest_log.str().c_str());
        return false;
    };
    // Everybody who is still in the room sees that many players, and it has settled.
    const auto settled = [&](uint32_t count) {
        return host.stage() == LanStage::seated && host.game().player_count == count &&
               std::ranges::all_of(guests, [&](const auto& entry) {
                   const auto& [name, guest] = entry;
                   return guest->rejected() || (guest->stage() == LanStage::seated &&
                                                guest->game().player_count == count);
               });
    };
    const auto join = [&](const char* name, uint8_t place, uint32_t count) {
        auto& guest = guests[name] = std::make_unique<LanRoom>(false, guest_log);
        OA_CHECK(guest->name("Join", "Rejecting"));
        OA_CHECK(guest->addresses(address(place), address(111)));
        for (int attempt = 0; attempt < 20 && !guest->selection(); ++attempt)
            OA_CHECK(guest->search().empty());
        OA_CHECK(guest->selection() != nullptr && guest->name_player(name));
        return guest->selection() && guest->connect().empty() &&
               until(name, [&] { return settled(count); });
    };
    const auto id_of = [&](uint8_t seat) {
        return on_host([&] { return host.game().players[seat].directplay_id; });
    };
    const auto reject = [&](uint32_t id) {
        return on_host([&] { return host.reject_player(id); }).empty();
    };
    const auto play_through = [&] {
        if (!join("Bea", 112, 2))
            return false;
        OA_CHECK(guests["Bea"]->click_name(2, guest_names) == RowClick::changed);
        if (!until("Bea's computer player", [&] { return settled(3); }) || !join("Cyd", 113, 4))
            return false;
        OA_CHECK(on_host([&] { return host.player_name(1); }) == "Bea");
        OA_CHECK(on_host([&] { return host.player_name(3); }) == "Cyd");
        const auto bea = id_of(1), cyd = id_of(3);

        // A guest's click asks nothing, and a guest cannot put anybody out.
        for (auto& [name, guest] : guests)
            for (uint8_t seat = 0; seat < 4; ++seat) {
                OA_CHECK(!guest->may_reject(seat));
                if (!guest->own_seat(seat))
                    OA_CHECK(guest->click_name(seat, guest_names) == RowClick::none);
                const auto id = guest->game().players[seat].directplay_id;
                OA_CHECK(guest->reject_player(id).empty());
            }
        // The host is asked about anybody but its own players. The click alone changes nothing.
        on_host([&] {
            OA_CHECK(!host.may_reject(0));
            for (const uint8_t seat : {1, 2, 3})
                OA_CHECK(host.may_reject(seat) && host.click_name(seat, names) == RowClick::ask);
            OA_CHECK(!host.may_reject(4) && !host.may_reject(8));
        });
        OA_CHECK(until("the room as it was", [&] { return settled(4); }));

        OA_CHECK(reject(bea));
        if (!until("Bea out of the room", [&] { return ended["Bea"] != "" && settled(2); }))
            return false;
        OA_CHECK(guests["Bea"]->rejected() && !guests["Bea"]->creator_left());
        OA_CHECK(ended["Cyd"].empty() && !guests["Cyd"]->rejected());
        // The record names the player and says why: 1, the original's reason for a host's answer.
        std::string record = "19";
        for (int shift = 0; shift < 32; shift += 8) {
            char byte[3];
            std::snprintf(byte, sizeof byte, "%02x", (bea >> shift) & 255U);
            record += byte;
        }
        const std::regex sent("Kingdoms sent frame [0-9a-f]*" + record + "01");
        OA_CHECK(on_host([&] { return std::regex_search(host_log.str(), sent); }));
        const auto free = [&](const LanRoom& room, std::string_view name) {
            for (uint8_t seat = 0; seat < OA_KINGDOMS_PLAYER_COUNT; ++seat)
                if (room.game().players[seat].occupied && room.player_name(seat) == name)
                    return false;
            return true;
        };
        on_host([&] {
            OA_CHECK(!host.game().players[1].occupied && !host.closed(1));
            OA_CHECK(!host.game().players[2].occupied && !host.closed(2));
        });
        // Bea's machine is still in the session. Nobody seats them again meanwhile, nor
        // once it has gone.
        const auto stays = [&] {
            const auto end = std::chrono::steady_clock::now() + std::chrono::milliseconds(300);
            return until("a quiet room", [&] {
                OA_CHECK(host.game().player_count == 2 && free(host, "Bea"));
                OA_CHECK(free(*guests["Cyd"], "Bea"));
                return std::chrono::steady_clock::now() > end && settled(2);
            });
        };
        OA_CHECK(stays());
        guests.erase("Bea");
        OA_CHECK(stays());
        // An answer that comes after the player has gone puts nobody out.
        OA_CHECK(reject(bea) && stays());

        // The next guest takes the row, and the host can put out whoever has it.
        if (!join("Dee", 114, 3))
            return false;
        OA_CHECK(on_host([&] { return host.player_name(1); }) == "Dee");
        OA_CHECK(reject(id_of(1)));
        if (!until("Dee out of the room", [&] { return ended["Dee"] != "" && settled(2); }))
            return false;
        // The last guest out leaves the host waiting for the next one.
        OA_CHECK(reject(cyd));
        if (!until("Cyd out of the room", [&] {
                return ended["Cyd"] != "" && host.stage() == LanStage::waiting;
            }))
            return false;
        OA_CHECK(guests["Dee"]->rejected() && guests["Cyd"]->rejected());
        guests.clear();
        OA_CHECK(on_host([&] { return host.game().player_count; }) == 1);
        return join("Eve", 115, 2) && on_host([&] { return host.player_name(1); }) == "Eve";
    };
    OA_CHECK(play_through());
    stop = true;
    pump.join();
}

/// Both players of a room seat computer players. Each machine runs its own, and
/// every machine sees the same four players, in two groups, one for each machine.
///
/// Before that the host has a row while it is alone, a guest joins under the
/// name it gave after it had found the game, and both see how long the other's
/// messages take and the colours each one picks.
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
    OA_CHECK(host.name("Ada", "Quartet") && guest.name("Join", "Quartet"));
    OA_CHECK(host.addresses(address(97), "") && guest.addresses(address(98), address(97)));
    OA_CHECK(host.connect().empty());
    // A host who waits alone has its row, and turns its colour there.
    OA_CHECK(host.stage() == LanStage::waiting && host.game().player_count == 1);
    OA_CHECK(host.player_name(0) == "Ada" && host.info(0).host);
    OA_CHECK(host.choose_team(2, 0).empty());
    OA_CHECK(host.click_name(0, host_names) == RowClick::changed);
    OA_CHECK((host.info(0).flags_hi & OA_KINGDOMS_INFO_HI_OPEN) != 0);
    OA_CHECK(host.seat_team(0) == 4 && host.game().player_count == 1);
    OA_CHECK(host.click_name(0, host_names) == RowClick::changed);
    OA_CHECK((host.info(0).flags_hi & OA_KINGDOMS_INFO_HI_OPEN) == 0);
    OA_CHECK(host.seat_team(0) == 4 && host.player_name(0) == "Ada");
    const auto first_colour = host.info(0).colour;
    OA_CHECK(first_colour == 0);
    OA_CHECK(host.choose_colour().empty());
    OA_CHECK(host.info(0).colour == 1 && host.game().players[0].clock_delta == 0);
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
        // The player's name is asked for once the games are listed.
        OA_CHECK(!guest.name_player("Seventeen-letters"));
        OA_CHECK(guest.name_player("Bea"));
        if (!guest.selection() || !guest.connect().empty())
            return false;
        if (!until("the first two players", [&] { return open(2); }))
            return false;
        OA_CHECK(on_host([&] { return host.player_name(1); }) == "Bea");
        OA_CHECK(guest.player_name(0) == "Bea" && guest.player_name(1) == "Ada");

        // Each machine learns how long the other one's answers take. A machine that
        // answers once in a while makes them take long enough to measure.
        constexpr auto pause = std::chrono::milliseconds(30);
        if (!until("both pings", [&] {
                std::this_thread::sleep_for(pause);
                return host.game().players[1].clock_delta > 0 &&
                       guest.game().players[1].clock_delta > 0;
            }))
            return false;
        OA_CHECK(
            host.game().players[0].clock_delta == 0 && guest.game().players[0].clock_delta == 0
        );

        // A guest's colour is the host's to give: the next one no other player has.
        const auto agreed = [&](uint8_t hosts, uint8_t guests) {
            return host.info(0).colour == hosts && guest.info(1).colour == hosts &&
                   host.info(1).colour == guests && guest.info(0).colour == guests;
        };
        if (!until("the first colours", [&] { return agreed(1, 0); }))
            return false;
        OA_CHECK(guest.choose_colour().empty());
        if (!until("the guest's colour past the host's", [&] { return agreed(1, 2); }))
            return false;
        OA_CHECK(on_host([&] { return host.choose_colour(); }).empty());
        if (!until("the host's colour past the guest's", [&] { return agreed(3, 2); }))
            return false;
        // Nobody turns another machine's player.
        OA_CHECK(guest.choose_colour(1).empty());
        OA_CHECK(on_host([&] { return host.choose_colour(1); }).empty());
        OA_CHECK(host.info(1).colour == 2 && guest.info(1).colour == 3);
        // A guest can watch and return, without the team, on both machines.
        OA_CHECK(guest.choose_team(0, 0).empty());
        if (!until("the guest's team", [&] { return host.seat_team(1) == 0; }))
            return false;
        for (const bool watching : {true, false}) {
            OA_CHECK(guest.click_name(0, guest_names) == RowClick::changed);
            OA_CHECK(bool(guest.info(0).flags_hi & OA_KINGDOMS_INFO_HI_OPEN) == watching);
            OA_CHECK(guest.seat_team(0) == 4 && guest.player_name(0) == "Bea");
            if (!until("the guest's place", [&] {
                    return bool(host.info(1).flags_hi & OA_KINGDOMS_INFO_HI_OPEN) == watching &&
                           host.seat_team(1) == 4 && open(2) && agreed(3, 2);
                }))
                return false;
        }
        // Neither another human nor a row past the last seat changes.
        OA_CHECK(guest.click_name(1, guest_names) == RowClick::none);
        OA_CHECK(guest.click_name(8, guest_names) == RowClick::none);

        OA_CHECK(on_host([&] { return host.click_name(2, host_names); }) == RowClick::changed);
        if (!until("the host's computer player", [&] { return open(3); }))
            return false;
        OA_CHECK(on_host([&] { return host.own_seat(2); }));
        OA_CHECK(!guest.own_seat(2));
        // It wears the first colour nobody has, which the host gave up.
        OA_CHECK(on_host([&] { return host.info(2).colour; }) == 0 && guest.info(2).colour == 0);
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

        // A guest who is ready no longer is once it has changed its colour.
        const auto worn = guest.info(0).colour;
        OA_CHECK(guest.toggle_guest_ready().empty());
        if (!until("the ready guest", [&] { return settled(3); }))
            return false;
        OA_CHECK(guest.choose_colour().empty());
        if (!until("the ready guest's new colour", [&] {
                return open(3) && guest.info(0).colour != worn &&
                       host.info(1).colour == guest.info(0).colour;
            }))
            return false;

        // Neither is it once it has seated a computer player.
        OA_CHECK(guest.toggle_guest_ready().empty());
        if (!until("the guest ready again", [&] { return settled(3); }))
            return false;
        OA_CHECK(guest.click_name(3, guest_names) == RowClick::changed);
        if (!until("the guest's computer player", [&] { return open(4); }))
            return false;
        OA_CHECK(guest.own_seat(3));
        OA_CHECK(on_host([&] { return host.info(3).colour; }) == 1 && guest.info(3).colour == 1);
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

/// The host's fields: built, both mutators, "boost" on, and Add for the first.
constexpr std::string_view host_list_fields =
    "508600011f3a9ead4b75af378178a3447577f2b6d91a7b6b62f0b1fe9a286e50e3"
    "137882000000000000000000000000000000000000000000000000000000000000"
    "0000ff020200000000000000000a72696467652d7061636503312e3293c855433e"
    "49df840105626f6f737404747275650972696467652d6b697403312e328c8ce1c4"
    "221f75fa0052040001000000";

/// A guest that built the whole list.
constexpr std::string_view whole_list_fields =
    "504c00011f3a9ead4b75af378178a3447577f2b6d91a7b6b62f0b1fe9a286e50e3"
    "137882000000000000000000000000000000000000000000000000000000000000"
    "0000ff02020000000000000000";

/// A guest without the second package, which it names and marks not installed.
constexpr std::string_view missing_package_fields =
    "504c00021f3a9ead4b75af378178a3447577f2b6d91a7b6b62f0b1fe9a286e50e3"
    "137882000000000000000000000000000000000000000000000000000000000000"
    "00000102020400000000000000";

/// A guest that got 17 of 32 mutators: lacking, with no position named or marked.
constexpr std::string_view partial_list_fields =
    "504c000260c7e6b73854cedf2d1ad9cc0a30e82e3603e0c4bae429fee28d685c81"
    "d6ae46000000000000000000000000000000000000000000000000000000000000"
    "0000ff20110000000000000000";

/// A mod's id, name and version, and its profile's digest.
constexpr std::string_view mod_fields =
    "10120005612d6d6f640541204d6f6403312e3000002020005c5c5c5c5c5c5c5c5c"
    "5c5c5c5c5c5c5c5c5c5c5c5c5c5c5c5c5c5c5c5c5c5c5c";

/// The profile's digest alone, for a mod whose version is too long to send.
constexpr std::string_view refused_version_fields =
    "2020005c5c5c5c5c5c5c5c5c5c5c5c5c5c5c5c5c5c5c5c5c5c5c5c5c5c5c5c5c5c"
    "5c5c";

/// What each side of a room sent of the mod and the mutators it plays: the
/// fields of its first agreement record after the engine's own, as hex digits.
struct AgreementFields {
    std::string host;
    std::string guest;
};

/// The fields after the engine's in the first agreement frame a room logged.
std::string first_agreement(const std::string& log) {
    // The frame's header, then the record's type, length and version.
    constexpr std::size_t before_fields = 2 * (4 + 1 + 2 + 1);
    // A field's tag and its length, low byte first.
    constexpr std::size_t field_header = 2 * (1 + 2);
    std::smatch found;
    if (!std::regex_search(log, found, std::regex("Kingdoms agreement frame ([0-9a-f]+) sealed")))
        return "no agreement";
    const std::string digits = found[1].str().substr(before_fields);
    if (!digits.starts_with("01"))
        return "no engine field";
    const auto engine_bytes = std::stoul(digits.substr(2, 2), nullptr, 16);
    return digits.substr(field_header + 2 * engine_bytes);
}

/// Seats one guest in a host's room and returns what each said of its loadout.
///
/// @param base the first of two loopback addresses of the room's own
/// @param profile the mod both play, or null
/// @param chosen the host's mutators
/// @param guest_folder the guest's Mutators folder
AgreementFields exchange_loadouts(
    int base,
    const oa::data::mod_profile::ModProfile* profile,
    std::span<const oa::data::mutators::ResolvedMutator> chosen,
    const std::filesystem::path& guest_folder
) {
    const auto address = oa::kingdoms::app::tests::loopback_address;
    std::ostringstream host_log;
    std::ostringstream guest_log;
    LanRoom host(true, host_log);
    LanRoom guest(false, guest_log);
    host.set_loadout(profile, chosen, {});
    guest.set_loadout(profile, {}, guest_folder);
    OA_CHECK(host.name("Ada", "Quartet") && guest.name("Bea", "Quartet"));
    OA_CHECK(host.addresses(address(base), ""));
    OA_CHECK(guest.addresses(address(base + 1), address(base)));
    OA_CHECK(host.connect().empty());
    std::atomic<bool> stop{};
    std::thread pump([&] {
        while (!stop && host.poll(true).empty())
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
    });
    for (int attempt = 0; attempt < 20 && !guest.selection(); ++attempt)
        if (!guest.search().empty())
            break;
    OA_CHECK(guest.selection() != nullptr);
    OA_CHECK(guest.connect().empty());
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
    while (std::chrono::steady_clock::now() < deadline &&
           guest_log.str().find("Kingdoms agreement frame") == std::string::npos &&
           guest.poll(true).empty())
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    stop = true;
    pump.join();
    return {first_agreement(host_log.str()), first_agreement(guest_log.str())};
}

/// Writes a mutator package that names its clash mode and has one toggle.
void write_mutator(const std::filesystem::path& folder, const std::string& id, const char* mode) {
    std::filesystem::create_directories(folder / id);
    std::ofstream(folder / id / "oamut.yaml", std::ios::binary)
        << "oamut: 1\nid: " << id << "\nname: \"Ridge\"\nversion: \"1.2\"\nauthor:\n"
        << "  name: \"Ada\"\ntags: [\"gameplay\"]\nworks-with: [\"*\"]\nlayers: [\"units\"]\n"
        << "clashes: " << mode << "\noptions:\n  boost:\n    type: toggle\n"
        << "    label: \"Boost\"\n    default: false\n";
    std::ofstream(folder / id / "mutator.lua", std::ios::binary)
        << "function mutate(ctx)\n  return {}\nend\n";
}

/// The mutator of an id installed in a folder, its toggle on when asked.
oa::data::mutators::ResolvedMutator
installed_mutator(const std::filesystem::path& folder, const std::string& id, bool boost) {
    namespace mutators = oa::data::mutators;
    mutators::MutatorChoice choice;
    choice.target = id;
    if (boost)
        choice.options.emplace_back("boost", "true");
    std::string error;
    auto found = mutators::resolve_choice(choice, folder, &error);
    if (!found)
        std::fprintf(stderr, "%s: %s\n", id.c_str(), error.c_str());
    OA_CHECK(found.has_value());
    return found.value_or(mutators::ResolvedMutator{});
}

/// Tells whether a side sent the bytes expected, and prints the ones it sent when not.
bool same_bytes(const char* what, const std::string& sent, std::string_view expected) {
    if (sent == expected)
        return true;
    std::fprintf(stderr, "%s: %s\n", what, sent.c_str());
    return false;
}

/// The bytes a room's host and guest say of the host's mutators: a whole
/// list the guest builds, a package the guest does not have, and a list too
/// long for one record. A mod whose version the record refuses is not sent.
void rooms_say_what_they_play() {
    const auto scratch = oa::test::make_scratch_directory("kingdoms-lan-loadout");
    const auto full = scratch / "full";
    const auto part = scratch / "part";
    write_mutator(full, "ridge-pace", "add");
    write_mutator(full, "ridge-kit", "replace");
    write_mutator(part, "ridge-pace", "add");
    const std::vector chosen{
        installed_mutator(full, "ridge-pace", true), installed_mutator(full, "ridge-kit", false)
    };

    const auto whole = exchange_loadouts(103, nullptr, chosen, full);
    OA_CHECK(same_bytes("whole list, host", whole.host, host_list_fields));
    OA_CHECK(same_bytes("whole list, guest", whole.guest, whole_list_fields));

    const auto missing = exchange_loadouts(105, nullptr, chosen, part);
    OA_CHECK(missing.host == whole.host);
    OA_CHECK(same_bytes("missing package, guest", missing.guest, missing_package_fields));

    // Thirty-two mutators whose names alone need more than one record.
    std::vector<oa::data::mutators::ResolvedMutator> many;
    for (int at = 0; at < 32; ++at) {
        auto one = chosen[1];
        one.manifest.id = "a-mutator-with-a-long-name-of-its-own-" + std::to_string(at);
        many.push_back(std::move(one));
    }
    const auto partial = exchange_loadouts(107, nullptr, many, full);
    OA_CHECK(same_bytes("partial list, guest", partial.guest, partial_list_fields));

    oa::data::mod_profile::ModProfile profile;
    profile.id = "a-mod";
    profile.name = "A Mod";
    profile.version = "1.0";
    profile.sim_hash.fill(0x5c);
    const auto named = exchange_loadouts(109, &profile, {}, full);
    OA_CHECK(same_bytes("a mod, host", named.host, mod_fields));
    OA_CHECK(named.guest == named.host);
    profile.version = std::string(33, '1');
    const auto refused = exchange_loadouts(111, &profile, {}, full);
    OA_CHECK(same_bytes("a refused version, host", refused.host, refused_version_fields));
    OA_CHECK(refused.guest == refused.host);
    std::filesystem::remove_all(scratch);
}

/// How often a line stands in a room's log.
std::size_t lines_with(const std::ostringstream& log, std::string_view words) {
    const std::string text = log.str();
    std::size_t count = 0;
    for (auto at = text.find(words); at != std::string::npos; at = text.find(words, at + 1))
        ++count;
    return count;
}

/// A host changes its mutators while a guest is in the room: twice before the
/// guest has answered the first list, then once the room is ready, then to
/// none, and at last to one the guest does not have.
void a_changed_list_is_agreed_again() {
    const auto scratch = oa::test::make_scratch_directory("kingdoms-lan-relist");
    const auto full = scratch / "full";
    const auto part = scratch / "part";
    for (const char* id : {"ridge-pace", "ridge-kit"}) {
        write_mutator(full, id, "add");
        write_mutator(part, id, "add");
    }
    write_mutator(full, "ridge-rare", "add");
    const std::vector pace{installed_mutator(full, "ridge-pace", false)};
    const std::vector boosted{installed_mutator(full, "ridge-pace", true)};
    const std::vector kit{installed_mutator(full, "ridge-kit", false)};
    const std::vector rare{installed_mutator(full, "ridge-rare", false)};

    const auto address = oa::kingdoms::app::tests::loopback_address;
    std::ostringstream host_log;
    std::ostringstream guest_log;
    LanRoom host(true, host_log);
    LanRoom guest(false, guest_log);
    host.set_loadout(nullptr, pace, full);
    guest.set_loadout(nullptr, {}, part);
    OA_CHECK(host.resend_loadout().empty());
    OA_CHECK(host.name("Ada", "Quartet") && guest.name("Bea", "Quartet"));
    OA_CHECK(host.addresses(address(113), ""));
    OA_CHECK(guest.addresses(address(114), address(113)));
    OA_CHECK(host.connect().empty());
    std::atomic<bool> stop{};
    std::thread pump([&] {
        while (!stop && host.poll(true).empty())
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
    });
    for (int attempt = 0; attempt < 20 && !guest.selection(); ++attempt)
        if (!guest.search().empty())
            break;
    OA_CHECK(guest.selection() != nullptr);
    OA_CHECK(guest.connect().empty());
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(20);
    while (std::chrono::steady_clock::now() < deadline && host.stage() < LanStage::opening)
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    stop = true;
    pump.join();

    // From here both rooms are polled in turn, so the guest reads nothing
    // between the host's first list and its last.
    std::string host_problem;
    std::string guest_problem;
    const auto until = [&](const char* what, const auto& done) {
        const auto end = std::chrono::steady_clock::now() + std::chrono::seconds(20);
        while (!done() && std::chrono::steady_clock::now() < end) {
            if (guest_problem.empty())
                guest_problem = guest.poll(true);
            if (host_problem.empty())
                host_problem = host.poll(true);
        }
        if (!done())
            std::fprintf(
                stderr,
                "no %s: %s / %s\n%s\n%s\n",
                what,
                host_problem.c_str(),
                guest_problem.c_str(),
                host_log.str().c_str(),
                guest_log.str().c_str()
            );
        OA_CHECK(done());
        return done();
    };
    const auto change = [&](std::span<const oa::data::mutators::ResolvedMutator> list) {
        host.set_loadout(nullptr, list, full);
        OA_CHECK(host.resend_loadout().empty());
    };
    const auto played = [&](std::string_view id) {
        const auto list = guest.match_mutators();
        return list.size() == 1 && list.front().manifest.id == id;
    };
    const auto agreed = [&](std::size_t count) {
        return lines_with(host_log, "Kingdoms guest loadout agrees") == count;
    };
    const auto play_through = [&] {
        OA_CHECK(host.stage() == LanStage::opening);
        change(boosted);
        change(kit);
        if (!until("answer to the last list", [&] { return agreed(1); }))
            return;
        OA_CHECK(lines_with(host_log, "answers an earlier list") == 2);
        OA_CHECK(lines_with(guest_log, "1 mutators, taken") == 3);
        OA_CHECK(played("ridge-kit"));
        OA_CHECK(guest.resend_loadout().empty());

        if (!until("the guest's seat", [&] { return guest.stage() == LanStage::seated; }))
            return;
        OA_CHECK(guest.toggle_guest_ready().empty());
        if (!until("a ready room", [&] { return host.stage() == LanStage::ready; }))
            return;
        // The host cannot start on the answer to the list before.
        change(pace);
        OA_CHECK(host.stage() == LanStage::seated);
        OA_CHECK(!host.start_host());
        // The guest has not read the new list, so the room stays as it is.
        for (int turn = 0; turn < 20; ++turn) {
            host_problem = host.poll(true);
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }
        OA_CHECK(host_problem.empty() && host.stage() == LanStage::seated);
        if (!until("a ready room again", [&] { return host.stage() == LanStage::ready; }))
            return;
        OA_CHECK(agreed(2));
        OA_CHECK(played("ridge-pace"));

        change({});
        if (!until("a ready room without mutators", [&] {
                return host.stage() == LanStage::ready;
            }))
            return;
        OA_CHECK(agreed(3));
        OA_CHECK(guest.match_mutators().empty());
        OA_CHECK(host_problem.empty() && guest_problem.empty());

        change(rare);
        if (!until("a refusal", [&] { return !host_problem.empty() && !guest_problem.empty(); }))
            return;
        OA_CHECK(host_problem == "The other player does not have ridge-rare.");
        OA_CHECK(guest_problem == "This machine does not have the host's mutator ridge-rare.");
    };
    play_through();
    std::filesystem::remove_all(scratch);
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
    names_are_as_long_as_an_accounts();
    guest_keeps_early_load_state();
    the_recording_line_is_told_once();
#if defined(__linux__)
    launched_room_reaches_the_start();
    launched_room_advertises_its_launch();
    launched_room_waits_for_its_players();
    a_full_launched_room_closes_its_empty_rows();
    a_listed_game_shows_its_new_map();
    long_names_are_read_whole("Longnamed_abcdef", "Longnamed_abc");
    long_names_are_read_whole("Longnamed_abc", "Longnamed_abcdef");
    four_players_settle_the_room();
    the_scores_of_an_online_battle_fall_due();
    a_lone_host_sets_up_its_room();
    a_host_puts_guests_out();
    two_players_seat_computers();
    guest_announces_the_advertised_address();
    rooms_say_what_they_play();
    a_changed_list_is_agreed_again();
#else
    std::puts("Four rooms need four loopback addresses, which only Linux routes by default.");
#endif
    return oa::test::check_exit_status();
}
